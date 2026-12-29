import '../src/styles.css'
import { Simulation } from './simulation/Simulation'
import { SpawnByTemplate, type TemplateName } from './simulation/Templates'
import { CanvasRenderer, type DebugRenderOptions } from './ui/CanvasRenderer'
import { McpBridgeClient } from './mcp/McpBridgeClient'

const viewport = document.getElementById('viewport') as HTMLElement
const canvas = document.getElementById('sim-canvas') as HTMLCanvasElement
const btnToggle = document.getElementById('btn-toggle') as HTMLButtonElement
const btnStep = document.getElementById('btn-step') as HTMLButtonElement
const btnRestart = document.getElementById('btn-restart') as HTMLButtonElement
const btnResetCamera = document.getElementById('btn-reset-camera') as HTMLButtonElement
const speedRange = document.getElementById('speed-range') as HTMLInputElement
const speedVal = document.getElementById('speed-val') as HTMLSpanElement
const zoomVal = document.getElementById('zoom-val') as HTMLSpanElement
const spawnSelect = document.getElementById('spawn-template') as HTMLSelectElement

const initPlants = document.getElementById('init-plants') as HTMLInputElement
const initHerbivores = document.getElementById('init-herbivores') as HTMLInputElement
const initPredators = document.getElementById('init-predators') as HTMLInputElement

const dbgGrid = document.getElementById('dbg-grid') as HTMLInputElement
const dbgFoodDetect = document.getElementById('dbg-food-detect') as HTMLInputElement
const dbgEat = document.getElementById('dbg-eat') as HTMLInputElement
const dbgFlee = document.getElementById('dbg-flee') as HTMLInputElement

const sim = new Simulation()
const renderer = new CanvasRenderer(canvas, sim.width, sim.height, sim.grid.cellSize)

const debugOptions: DebugRenderOptions = {
  showGrid: false,
  showFoodDetectRadius: false,
  showEatRadius: false,
  showFleeRadius: false,
}

let isRunning = true
let speedMultiplier = 1
let accumulator = 0
let lastFrameTime = performance.now()

let isPointerDown = false
let didDrag = false
let startX = 0
let startY = 0
let lastX = 0
let lastY = 0
const DRAG_THRESHOLD_PX = 4

function GetCanvasCoords(e: MouseEvent): { x: number; y: number } {
  const rect = canvas.getBoundingClientRect()
  return {
    x: e.clientX - rect.left,
    y: e.clientY - rect.top,
  }
}

function ReadInitialCounts() {
  return {
    plants: Math.max(0, Number(initPlants.value) || 0),
    herbivores: Math.max(0, Number(initHerbivores.value) || 0),
    predators: Math.max(0, Number(initPredators.value) || 0),
  }
}

function RenderFrame(): void {
  renderer.Render(sim.world, debugOptions)
  zoomVal.textContent = `${renderer.GetZoom().toFixed(2)}x`
}

function UpdateStatsUI(): void {
  const s = sim.GetStats()
  document.getElementById('stat-time')!.textContent = s.time.toFixed(1)
  document.getElementById('stat-total')!.textContent = String(s.total)
  document.getElementById('stat-photo')!.textContent = String(s.photosynthesizing)
  document.getElementById('stat-plant-eat')!.textContent = String(s.plantEaters)
  document.getElementById('stat-animal-eat')!.textContent = String(s.animalEaters)
  document.getElementById('stat-mobile')!.textContent = String(s.mobile)
}

const resizeObserver = new ResizeObserver((entries) => {
  const { width, height } = entries[0].contentRect
  if (renderer.Resize(width, height, window.devicePixelRatio || 1)) {
    RenderFrame()
  }
})
resizeObserver.observe(viewport)

sim.Reset(ReadInitialCounts())
RenderFrame()
UpdateStatsUI()
new McpBridgeClient(sim, () => {
  RenderFrame()
  UpdateStatsUI()
})

btnToggle.addEventListener('click', () => {
  isRunning = !isRunning
  btnToggle.textContent = isRunning ? 'Пауза' : 'Запуск'
  lastFrameTime = performance.now()
})

btnStep.addEventListener('click', () => {
  if (isRunning) {
    isRunning = false
    btnToggle.textContent = 'Запуск'
  }
  sim.Step()
  RenderFrame()
  UpdateStatsUI()
})

speedRange.addEventListener('input', () => {
  speedMultiplier = Number(speedRange.value)
  speedVal.textContent = `${speedMultiplier}x`
})

btnRestart.addEventListener('click', () => {
  sim.Reset(ReadInitialCounts(), Date.now())
  accumulator = 0
  RenderFrame()
  UpdateStatsUI()
})

canvas.addEventListener(
  'wheel',
  (e) => {
    e.preventDefault()
    const { x, y } = GetCanvasCoords(e)
    const factor = e.deltaY < 0 ? 1.15 : 1 / 1.15
    renderer.ZoomAt(x, y, factor)
    RenderFrame()
  },
  { passive: false },
)

canvas.addEventListener('mousedown', (e) => {
  if (e.button !== 0 && e.button !== 1) return
  isPointerDown = true
  didDrag = false
  startX = e.clientX
  startY = e.clientY
  lastX = e.clientX
  lastY = e.clientY
})

window.addEventListener('mousemove', (e) => {
  if (!isPointerDown) return

  if (Math.hypot(e.clientX - startX, e.clientY - startY) > DRAG_THRESHOLD_PX) {
    didDrag = true
    canvas.classList.add('panning')
  }

  if (didDrag) {
    renderer.PanByScreenDelta(e.clientX - lastX, e.clientY - lastY)
    RenderFrame()
  }

  lastX = e.clientX
  lastY = e.clientY
})

window.addEventListener('mouseup', () => {
  isPointerDown = false
  canvas.classList.remove('panning')
})

btnResetCamera.addEventListener('click', () => {
  renderer.ResetCamera()
  RenderFrame()
})

const bindDebugCheckbox = (el: HTMLInputElement, key: keyof DebugRenderOptions) => {
  el.addEventListener('change', () => {
    debugOptions[key] = el.checked
    RenderFrame()
  })
}

bindDebugCheckbox(dbgGrid, 'showGrid')
bindDebugCheckbox(dbgFoodDetect, 'showFoodDetectRadius')
bindDebugCheckbox(dbgEat, 'showEatRadius')
bindDebugCheckbox(dbgFlee, 'showFleeRadius')

canvas.addEventListener('click', (e) => {
  if (didDrag) {
    didDrag = false
    return
  }

  const { x, y } = GetCanvasCoords(e)
  const worldPos = renderer.ScreenToWorld(x, y)
  if (!worldPos) return

  const template = spawnSelect.value as TemplateName
  SpawnByTemplate(sim.world, template, worldPos.x, worldPos.y)
  sim.grid.Rebuild(sim.world)

  RenderFrame()
  UpdateStatsUI()
})

function Loop(now: number): void {
  const realDt = Math.min(0.1, (now - lastFrameTime) / 1000)
  lastFrameTime = now

  if (isRunning) {
    accumulator += realDt * speedMultiplier
    while (accumulator >= sim.fixedDt) {
      sim.Step(sim.fixedDt)
      accumulator -= sim.fixedDt
    }
    RenderFrame()
    UpdateStatsUI()
  }

  requestAnimationFrame(Loop)
}

requestAnimationFrame(Loop)