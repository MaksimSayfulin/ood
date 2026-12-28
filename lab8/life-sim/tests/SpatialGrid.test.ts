import { describe, it, expect } from 'vitest'
import { World } from '../src/ecs/World'
import type { ComponentMap } from '../src/simulation/Components'
import { SpatialGrid } from '../src/simulation/SpatialGrid'

describe('SpatialGrid', () => {
  it('находит сущность в соседней ячейке, если она попадает в радиус', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)

    const a = world.CreateEntity()
    const b = world.CreateEntity()
    world.AddComponent(a, 'position', { x: 9, y: 5 })
    world.AddComponent(b, 'position', { x: 11, y: 5 })

    grid.Rebuild(world)

    const found = grid.QueryRadius(world, 9, 5, 3, a)
    expect(found).toEqual([b])
  })

  it('исключает слишком удалённую сущность даже внутри той же ячейки', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)

    const a = world.CreateEntity()
    const b = world.CreateEntity()
    world.AddComponent(a, 'position', { x: 1, y: 1 })
    world.AddComponent(b, 'position', { x: 9, y: 9 })

    grid.Rebuild(world)

    const found = grid.QueryRadius(world, 1, 1, 5, a)
    expect(found).toEqual([])
  })

  it('актуализирует индекс после перемещения и удаления сущностей', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)

    const a = world.CreateEntity()
    const b = world.CreateEntity()
    world.AddComponent(a, 'position', { x: 5, y: 5 })
    world.AddComponent(b, 'position', { x: 6, y: 5 })

    grid.Rebuild(world)
    expect(grid.QueryRadius(world, 5, 5, 3, a)).toEqual([b])

    world.GetComponent(b, 'position')!.x = 50
    grid.Rebuild(world)
    expect(grid.QueryRadius(world, 5, 5, 3, a)).toEqual([])
    expect(grid.QueryRadius(world, 50, 5, 3)).toEqual([b])

    world.DestroyEntity(b)
    world.Flush()
    grid.Rebuild(world)
    expect(grid.QueryRadius(world, 50, 5, 3)).toEqual([])
  })
})