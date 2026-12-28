import { describe, it, expect } from 'vitest'
import { World } from '../src/ecs/World'

interface TestComponents {
  pos: { x: number; y: number }
  vel: { vx: number; vy: number }
}

describe('ECS World', () => {
  it('создаёт сущность, добавляет и удаляет компоненты', () => {
    const world = new World<TestComponents>()
    const e = world.CreateEntity()

    world.AddComponent(e, 'pos', { x: 1, y: 2 })
    expect(world.HasComponent(e, 'pos')).toBe(true)
    expect(world.GetComponent(e, 'pos')).toEqual({ x: 1, y: 2 })

    world.RemoveComponent(e, 'pos')
    expect(world.HasComponent(e, 'pos')).toBe(false)
  })

  it('меняет результат query при изменении состава компонентов той же сущности', () => {
    const world = new World<TestComponents>()
    const e = world.CreateEntity()

    world.AddComponent(e, 'pos', { x: 0, y: 0 })
    expect(world.Query('pos', 'vel')).toEqual([])

    world.AddComponent(e, 'vel', { vx: 1, vy: 0 })
    expect(world.Query('pos', 'vel')).toEqual([e])

    world.RemoveComponent(e, 'vel')
    expect(world.Query('pos', 'vel')).toEqual([])
  })

  it('корректно обрабатывает отложенное удаление через flush', () => {
    const world = new World<TestComponents>()
    const e = world.CreateEntity()
    world.AddComponent(e, 'pos', { x: 5, y: 5 })

    world.DestroyEntity(e)
    expect(world.IsAlive(e)).toBe(false)
    expect(world.Query('pos')).toEqual([])

    world.Flush()
    expect(world.GetEntityCount()).toBe(0)
  })
})