import type { EntityID } from '../ecs/World'
import type { Simulation } from '../simulation/Simulation'

interface BridgeRequest {
  id: string
  action: string
  params: Record<string, unknown>
}

interface MutateParams {
  entityId?: number
  query?: string[]
  limit?: number
  set?: Record<string, unknown>
  remove?: string[]
}

function MergeComponent(existing: unknown, patch: unknown): unknown {
  const cloned = structuredClone(patch)
  const isObj = (v: unknown): v is Record<string, unknown> =>
    typeof v === 'object' && v !== null && !Array.isArray(v)

  return isObj(existing) && isObj(cloned)
    ? { ...existing, ...cloned }
    : cloned
}

export class McpBridgeClient {
  private sim: Simulation
  private url: string
  private onChanged: () => void

  constructor(sim: Simulation, onChanged: () => void, url = 'ws://localhost:8765') {
    this.sim = sim
    this.onChanged = onChanged
    this.url = url
    this.Connect()
  }

  private Connect(): void {
    const ws = new WebSocket(this.url)

    ws.onmessage = (event) => {
      let req: BridgeRequest
      try {
        req = JSON.parse(String(event.data)) as BridgeRequest
      } catch {
        return
      }

      try {
        const result = this.HandleAction(req.action, req.params ?? {})
        ws.send(JSON.stringify({ id: req.id, result }))
      } catch (err) {
        ws.send(
          JSON.stringify({
            id: req.id,
            error: err instanceof Error ? err.message : String(err),
          }),
        )
      }
    }

    ws.onclose = () => {
      setTimeout(() => this.Connect(), 2000)
    }

    ws.onerror = () => {
      ws.close()
    }
  }

  private HandleAction(action: string, params: Record<string, unknown>): unknown {
    const world = this.sim.world as {
      CreateEntity: () => EntityID
      DestroyEntity: (id: EntityID) => void
      Flush: () => void
      IsAlive: (id: EntityID) => boolean
      Query: (...names: string[]) => EntityID[]
      AddComponent: (id: EntityID, name: string, data: unknown) => void
      GetComponent: (id: EntityID, name: string) => unknown
      RemoveComponent: (id: EntityID, name: string) => void
      GetAllComponents: (id: EntityID) => Record<string, unknown>
      GetComponentNames: () => string[]
    }

    switch (action) {
      case 'get_world_state': {
        const sampleIds = world.Query('position').slice(0, 10)
        return {
          width: this.sim.width,
          height: this.sim.height,
          stats: this.sim.GetStats(),
          componentNames: world.GetComponentNames(),
          systems: this.sim.systems.List(),
          sampleEntities: sampleIds.map((id) => ({
            id,
            components: world.GetAllComponents(id),
          })),
        }
      }

      case 'inspect_entity': {
        const id = Number(params.entityId) as EntityID
        if (!world.IsAlive(id)) throw new Error(`Сущность ${id} не найдена`)
        return { id, components: world.GetAllComponents(id) }
      }

      case 'mutate_components': {
        const { entityId, query = [], limit, set = {}, remove = [] } = params as MutateParams

        const candidates = entityId !== undefined
          ? [entityId as EntityID]
          : world.Query(...query)

        const targets = candidates
          .filter((id) => world.IsAlive(id))
          .slice(0, limit)

        for (const id of targets) {
          for (const [name, data] of Object.entries(set)) {
            const merged = MergeComponent(world.GetComponent(id, name), data)
            world.AddComponent(id, name, merged)
          }
          for (const name of remove) {
            world.RemoveComponent(id, name)
          }
        }

        if ('position' in set) {
          this.sim.grid.Rebuild(this.sim.world)
        }

        this.onChanged()
        return { affectedCount: targets.length }
      }
      
      case 'spawn_custom_entity': {
        const components = params.components as Record<string, unknown>
        if (!components || typeof components !== 'object') {
          throw new Error('Требуется объект components')
        }
        const id = world.CreateEntity()
        for (const [name, data] of Object.entries(components)) {
          world.AddComponent(id, name, structuredClone(data))
        }
        const pos = world.GetComponent(id, 'position') as { x: number; y: number } | undefined
        if (pos) this.sim.grid.Insert(id, pos.x, pos.y)

        this.onChanged()
        return { entityId: id }
      }

      case 'upsert_system': {
        const name = String(params.name)
        const order = Number(params.order ?? 45)
        const code = String(params.code)
        this.sim.systems.UpsertDynamic(name, order, code)
        this.onChanged()
        return { ok: true, systems: this.sim.systems.List() }
      }

      case 'toggle_system': {
        const name = String(params.name)
        const enabled = Boolean(params.enabled)
        const ok = this.sim.systems.SetEnabled(name, enabled)
        if (!ok) throw new Error(`Система "${name}" не найдена`)
        return { ok: true, systems: this.sim.systems.List() }
      }

      case 'remove_system': {
        const name = String(params.name)
        const ok = this.sim.systems.Remove(name)
        if (!ok) throw new Error(`Динамическая система "${name}" не найдена`)
        return { ok: true, systems: this.sim.systems.List() }
      }

      case 'step_simulation': {
        const steps = Math.max(1, Math.min(200, Number(params.steps ?? 1)))
        for (let i = 0; i < steps; i++) {
          this.sim.Step()
        }
        this.onChanged()
        return {
          stats: this.sim.GetStats(),
          systems: this.sim.systems.List(),
        }
      }

      default:
        throw new Error(`Неизвестная команда: ${action}`)
    }
  }
}