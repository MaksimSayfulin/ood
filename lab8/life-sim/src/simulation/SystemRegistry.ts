import type { SimWorld } from './Components'
import type { Rng } from './Rng'
import type { SpatialGrid } from './SpatialGrid'

export interface SystemContext {
  world: SimWorld
  grid: SpatialGrid
  rng: Rng
  width: number
  height: number
  dt: number
}

export type SystemFn = (ctx: SystemContext) => void

export interface RegisteredSystem {
  name: string
  order: number
  enabled: boolean
  isDynamic: boolean
  code?: string
  lastError?: string
  fn: SystemFn
}

export class SystemRegistry {
  private systems = new Map<string, RegisteredSystem>()
  private sorted: RegisteredSystem[] = []
  private dirty = false

  Register(name: string, order: number, fn: SystemFn, isDynamic = false, code?: string): void {
    this.systems.set(name, {
      name,
      order,
      enabled: true,
      isDynamic,
      code,
      lastError: undefined,
      fn,
    })
    this.dirty = true
  }

  UpsertDynamic(name: string, order: number, code: string): void {
    const compiled = new Function('ctx', `"use strict";\n${code}`) as SystemFn
    this.Register(name, order, compiled, true, code)
  }

  SetEnabled(name: string, enabled: boolean): boolean {
    const sys = this.systems.get(name)
    if (!sys) return false
    sys.enabled = enabled
    if (enabled) sys.lastError = undefined
    return true
  }

  Remove(name: string): boolean {
    const sys = this.systems.get(name)
    if (!sys || !sys.isDynamic) return false
    this.systems.delete(name)
    this.dirty = true
    return true
  }

  List(): Array<Omit<RegisteredSystem, 'fn'>> {
    this.EnsureSorted()
    return this.sorted.map(({ fn: _fn, ...meta }) => meta)
  }

  RunAll(ctx: SystemContext): void {
    this.EnsureSorted()
    for (const sys of this.sorted) {
      if (!sys.enabled) continue
      try {
        sys.fn(ctx)
      } catch (err) {
        sys.enabled = false
        sys.lastError = err instanceof Error ? err.message : String(err)
      }
    }
  }

  private EnsureSorted(): void {
    if (!this.dirty) return
    this.sorted = Array.from(this.systems.values()).sort((a, b) => a.order - b.order)
    this.dirty = false
  }
}