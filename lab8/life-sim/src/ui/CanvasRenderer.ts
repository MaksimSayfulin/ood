import type { SimWorld } from '../simulation/Components'

export interface DebugRenderOptions {
  showGrid: boolean
  showFoodDetectRadius: boolean
  showEatRadius: boolean
  showFleeRadius: boolean
}

const MIN_ZOOM = 0.5
const MAX_ZOOM = 10
const VIEWPORT_PADDING_PX = 28

export class CanvasRenderer {
  private canvas: HTMLCanvasElement
  private ctx: CanvasRenderingContext2D
  private worldWidth: number
  private worldHeight: number
  private cellSize: number

  private viewWidth = 800
  private viewHeight = 600
  private ratio = 1

  private baseScale = 1
  private zoom = 1
  private cameraX: number
  private cameraY: number

  constructor(
    canvas: HTMLCanvasElement,
    worldWidth: number,
    worldHeight: number,
    cellSize: number,
  ) {
    this.canvas = canvas
    const ctx = canvas.getContext('2d')
    if (!ctx) throw new Error('Не удалось получить 2D-контекст canvas')
    this.ctx = ctx

    const parent = canvas.parentElement
    if (parent && getComputedStyle(parent).position === 'static') {
      parent.style.position = 'relative'
    }
    canvas.style.position = 'absolute'
    canvas.style.inset = '0'
    canvas.style.width = '100%'
    canvas.style.height = '100%'

    this.worldWidth = worldWidth
    this.worldHeight = worldHeight
    this.cellSize = cellSize
    this.cameraX = worldWidth / 2
    this.cameraY = worldHeight / 2

    const initW = parent?.clientWidth || canvas.clientWidth || 800
    const initH = parent?.clientHeight || canvas.clientHeight || 600
    this.Resize(initW, initH, window.devicePixelRatio || 1)
  }

  Resize(cssWidth: number, cssHeight: number, rawRatio: number): boolean {
    const w = Math.max(1, Math.floor(cssWidth))
    const h = Math.max(1, Math.floor(cssHeight))
    const ratio = Math.max(1, rawRatio)

    const targetW = Math.round(w * ratio)
    const targetH = Math.round(h * ratio)

    if (
      this.viewWidth === w &&
      this.viewHeight === h &&
      this.ratio === ratio &&
      this.canvas.width === targetW &&
      this.canvas.height === targetH
    ) {
      return false
    }

    this.viewWidth = w
    this.viewHeight = h
    this.ratio = ratio

    this.canvas.width = targetW
    this.canvas.height = targetH
    this.ctx.setTransform(this.ratio, 0, 0, this.ratio, 0, 0)

    const availW = Math.max(1, this.viewWidth - VIEWPORT_PADDING_PX * 2)
    const availH = Math.max(1, this.viewHeight - VIEWPORT_PADDING_PX * 2)
    this.baseScale = Math.min(availW / this.worldWidth, availH / this.worldHeight)
    return true
  }

  GetZoom(): number {
    return this.zoom
  }

  GetScale(): number {
    return this.baseScale * this.zoom
  }

  ResetCamera(): void {
    this.zoom = 1
    this.cameraX = this.worldWidth / 2
    this.cameraY = this.worldHeight / 2
  }

  ZoomAt(screenX: number, screenY: number, factor: number): void {
    const before = this.ScreenToWorldRaw(screenX, screenY)
    this.zoom = Math.min(MAX_ZOOM, Math.max(MIN_ZOOM, this.zoom * factor))
    const after = this.ScreenToWorldRaw(screenX, screenY)

    this.cameraX += before.x - after.x
    this.cameraY += before.y - after.y
  }

  PanByScreenDelta(dxPx: number, dyPx: number): void {
    const scale = this.GetScale()
    this.cameraX -= dxPx / scale
    this.cameraY -= dyPx / scale
  }

  WorldToScreen(wx: number, wy: number): { x: number; y: number } {
    const scale = this.GetScale()
    return {
      x: this.viewWidth / 2 + (wx - this.cameraX) * scale,
      y: this.viewHeight / 2 + (wy - this.cameraY) * scale,
    }
  }

  ScreenToWorldRaw(sx: number, sy: number): { x: number; y: number } {
    const scale = this.GetScale()
    return {
      x: this.cameraX + (sx - this.viewWidth / 2) / scale,
      y: this.cameraY + (sy - this.viewHeight / 2) / scale,
    }
  }

  ScreenToWorld(sx: number, sy: number): { x: number; y: number } | null {
    const pos = this.ScreenToWorldRaw(sx, sy)
    if (pos.x < 0 || pos.x > this.worldWidth || pos.y < 0 || pos.y > this.worldHeight) {
      return null
    }
    return pos
  }

  Render(world: SimWorld, debug: DebugRenderOptions): void {
    const { ctx } = this
    const scale = this.GetScale()

    ctx.clearRect(0, 0, this.viewWidth, this.viewHeight)

    const topLeft = this.WorldToScreen(0, 0)
    const wPx = this.worldWidth * scale
    const hPx = this.worldHeight * scale

    ctx.save()
    ctx.shadowColor = 'rgba(0, 0, 0, 0.55)'
    ctx.shadowBlur = 24
    ctx.fillStyle = '#0d1526'
    ctx.fillRect(topLeft.x, topLeft.y, wPx, hPx)
    ctx.restore()

    this.DrawSpatialGrid(scale, debug.showGrid)

    ctx.strokeStyle = '#334155'
    ctx.lineWidth = 1.5
    ctx.strokeRect(topLeft.x, topLeft.y, wPx, hPx)

    if (debug.showFoodDetectRadius || debug.showEatRadius || debug.showFleeRadius) {
      this.DrawDebugRadii(world, scale, debug)
    }

    for (const id of world.Query('position', 'renderable')) {
      const pos = world.GetComponent(id, 'position')!
      const renderable = world.GetComponent(id, 'renderable')!
      const { x, y } = this.WorldToScreen(pos.x, pos.y)

      const baseR = Math.min(10, Math.max(4, renderable.radius * this.baseScale))
      const r = baseR * Math.pow(this.zoom, 0.75)

      if (
        x + r + 16 < 0 ||
        x - r - 16 > this.viewWidth ||
        y + r + 16 < 0 ||
        y - r - 16 > this.viewHeight
      ) {
        continue
      }

      const movement = world.GetComponent(id, 'movement')
      if (movement) {
        const vel = world.GetComponent(id, 'velocity')
        const angle =
          vel && (vel.vx !== 0 || vel.vy !== 0)
            ? Math.atan2(vel.vy, vel.vx)
            : movement.wanderAngle

        const tailLen = r + Math.max(4, r * 0.85)
        ctx.beginPath()
        ctx.moveTo(x, y)
        ctx.lineTo(x - Math.cos(angle) * tailLen, y - Math.sin(angle) * tailLen)
        ctx.strokeStyle = 'rgba(226, 232, 240, 0.85)'
        ctx.lineWidth = Math.max(1.4, r * 0.28)
        ctx.lineCap = 'round'
        ctx.stroke()
      }

      const hasPhoto = world.HasComponent(id, 'photosynthesis')
      const diet = world.GetComponent(id, 'diet')

      let fill = '#94a3b8'
      if (diet?.eatsAnimal) fill = '#ef4444'
      else if (diet?.eatsPlant) fill = '#facc15'
      else if (hasPhoto) fill = '#22c55e'

      ctx.beginPath()
      if (renderable.shape === 'triangle') {
        ctx.moveTo(x, y - r * 1.1)
        ctx.lineTo(x - r, y + r * 0.85)
        ctx.lineTo(x + r, y + r * 0.85)
        ctx.closePath()
      } else {
        const corner = Math.min(4, r * 0.35)
        ctx.roundRect(x - r, y - r, r * 2, r * 2, corner)
      }

      ctx.fillStyle = fill
      ctx.fill()

      ctx.strokeStyle = hasPhoto && diet ? '#22c55e' : 'rgba(9, 13, 22, 0.85)'
      ctx.lineWidth = hasPhoto && diet ? 2 : 1.2
      ctx.stroke()

      const energy = world.GetComponent(id, 'energy')
      if (energy && energy.max > 0) {
        const ratio = Math.max(0, Math.min(1, energy.current / energy.max))
        const barW = Math.max(10, r * 2.1)
        const barH = Math.max(2.5, Math.min(4.5, r * 0.35))
        const barX = x - barW / 2
        const barY = y - r * 1.15 - barH - 3

        ctx.fillStyle = 'rgba(15, 23, 42, 0.9)'
        ctx.fillRect(barX - 0.5, barY - 0.5, barW + 1, barH + 1)

        ctx.fillStyle = ratio > 0.5 ? '#4ade80' : ratio > 0.25 ? '#facc15' : '#f87171'
        ctx.fillRect(barX, barY, barW * ratio, barH)
      }
    }
  }

  private DrawSpatialGrid(scale: number, isDebugMode: boolean): void {
    const { ctx } = this
    const topLeft = this.WorldToScreen(0, 0)
    const bottomRight = this.WorldToScreen(this.worldWidth, this.worldHeight)

    ctx.save()
    ctx.strokeStyle = isDebugMode
      ? 'rgba(148, 163, 184, 0.32)'
      : 'rgba(148, 163, 184, 0.055)'
    ctx.lineWidth = 1
    ctx.beginPath()

    for (let x = this.cellSize; x < this.worldWidth; x += this.cellSize) {
      const sx = Math.round(topLeft.x + x * scale) + 0.5
      ctx.moveTo(sx, topLeft.y)
      ctx.lineTo(sx, bottomRight.y)
    }

    for (let y = this.cellSize; y < this.worldHeight; y += this.cellSize) {
      const sy = Math.round(topLeft.y + y * scale) + 0.5
      ctx.moveTo(topLeft.x, sy)
      ctx.lineTo(bottomRight.x, sy)
    }

    ctx.stroke()
    ctx.restore()
  }

  private DrawDebugRadii(
    world: SimWorld,
    scale: number,
    debug: DebugRenderOptions,
  ): void {
    const { ctx } = this
    ctx.save()
    ctx.lineWidth = 1.2

    if (debug.showFoodDetectRadius || debug.showEatRadius) {
      for (const id of world.Query('position', 'diet')) {
        const pos = world.GetComponent(id, 'position')!
        const diet = world.GetComponent(id, 'diet')!
        const { x, y } = this.WorldToScreen(pos.x, pos.y)

        if (debug.showFoodDetectRadius) {
          ctx.setLineDash([5, 4])
          ctx.strokeStyle = 'rgba(250, 204, 21, 0.35)'
          ctx.fillStyle = 'rgba(250, 204, 21, 0.03)'
          ctx.beginPath()
          ctx.arc(x, y, diet.detectRadius * scale, 0, Math.PI * 2)
          ctx.fill()
          ctx.stroke()
        }

        if (debug.showEatRadius) {
          ctx.setLineDash([])
          ctx.strokeStyle = 'rgba(249, 115, 22, 0.75)'
          ctx.fillStyle = 'rgba(249, 115, 22, 0.08)'
          ctx.beginPath()
          ctx.arc(x, y, diet.eatRadius * scale, 0, Math.PI * 2)
          ctx.fill()
          ctx.stroke()
        }
      }
    }

    if (debug.showFleeRadius) {
      ctx.setLineDash([6, 3])
      ctx.strokeStyle = 'rgba(56, 189, 248, 0.45)'
      ctx.fillStyle = 'rgba(56, 189, 248, 0.04)'
      for (const id of world.Query('position', 'flee')) {
        const pos = world.GetComponent(id, 'position')!
        const flee = world.GetComponent(id, 'flee')!
        const { x, y } = this.WorldToScreen(pos.x, pos.y)

        ctx.beginPath()
        ctx.arc(x, y, flee.detectRadius * scale, 0, Math.PI * 2)
        ctx.fill()
        ctx.stroke()
      }
    }

    ctx.restore()
  }
}