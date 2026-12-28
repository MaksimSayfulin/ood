import { describe, it, expect } from 'vitest'
import { World } from '../src/ecs/World'
import type { ComponentMap } from '../src/simulation/Components'
import { Rng } from '../src/simulation/Rng'
import { Simulation } from '../src/simulation/Simulation'
import { SpatialGrid } from '../src/simulation/SpatialGrid'
import { SpawnHerbivore, SpawnPlant, SpawnPredator } from '../src/simulation/Templates'
import { BehaviorSystem } from '../src/simulation/systems/BehaviorSystem'
import { DeathSystem } from '../src/simulation/systems/DeathSystem'
import { FeedingSystem } from '../src/simulation/systems/FeedingSystem'
import { MetabolismSystem } from '../src/simulation/systems/MetabolismSystem'
import { MovementSystem } from '../src/simulation/systems/MovementSystem'
import { PhotosynthesisSystem } from '../src/simulation/systems/PhotosynthesisSystem'
import { ReproductionSystem } from '../src/simulation/systems/ReproductionSystem'

describe('Фотосинтез и энергия', () => {
  it('увеличивает энергию и ограничивает её максимумом', () => {
    const world = new World<ComponentMap>()
    const plant = world.CreateEntity()
    world.AddComponent(plant, 'energy', { current: 95, max: 100 })
    world.AddComponent(plant, 'photosynthesis', { rate: 10 })

    PhotosynthesisSystem(world, 0.3)
    expect(world.GetComponent(plant, 'energy')!.current).toBeCloseTo(98)

    PhotosynthesisSystem(world, 1.0)
    expect(world.GetComponent(plant, 'energy')!.current).toBe(100)
  })

  it('расходует энергию пропорционально пройденному пути', () => {
    const world = new World<ComponentMap>()
    const id = world.CreateEntity()
    world.AddComponent(id, 'position', { x: 10, y: 10 })
    world.AddComponent(id, 'velocity', { vx: 5, vy: 0 })
    world.AddComponent(id, 'movement', {
      speed: 5,
      energyCostPerMeter: 2,
      wanderAngle: 0,
      wanderTimer: 5,
    })
    world.AddComponent(id, 'energy', { current: 50, max: 100 })

    MovementSystem(world, 100, 100, 1.0)

    expect(world.GetComponent(id, 'position')!.x).toBeCloseTo(15)
    expect(world.GetComponent(id, 'energy')!.current).toBeCloseTo(40)
  })

  it('удаляет организм при обнулении энергии', () => {
    const world = new World<ComponentMap>()
    const id = world.CreateEntity()
    world.AddComponent(id, 'energy', { current: 2, max: 100 })
    world.AddComponent(id, 'metabolism', { rate: 5 })

    MetabolismSystem(world, 1.0)
    expect(world.GetComponent(id, 'energy')!.current).toBe(0)

    DeathSystem(world)
    world.Flush()

    expect(world.IsAlive(id)).toBe(false)
    expect(world.Query('energy')).toEqual([])
  })
})

describe('Питание', () => {
  it('постепенно передаёт энергию подходящему потребителю', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)

    const herb = SpawnHerbivore(world, 10, 10)
    const plant = SpawnPlant(world, 11, 10)

    world.GetComponent(herb, 'energy')!.current = 50
    world.GetComponent(herb, 'diet')!.eatRate = 20
    world.GetComponent(plant, 'energy')!.current = 60

    grid.Rebuild(world)
    FeedingSystem(world, grid, 1.0)

    expect(world.GetComponent(herb, 'energy')!.current).toBeCloseTo(70)
    expect(world.GetComponent(plant, 'energy')!.current).toBeCloseTo(40)
  })

  it('запрещает поедание неподходящей пищи и самого себя', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)

    const herb = SpawnHerbivore(world, 10, 10)
    const pred1 = SpawnPredator(world, 10.5, 10)
    const pred2 = SpawnPredator(world, 10.8, 10)
    const plant = SpawnPlant(world, 50, 50) 

    const predNearPlant = SpawnPredator(world, 50.5, 50)

    world.GetComponent(herb, 'energy')!.current = 50
    world.GetComponent(pred1, 'energy')!.current = 50
    world.GetComponent(pred2, 'energy')!.current = 50
    world.GetComponent(predNearPlant, 'energy')!.current = 50
    world.GetComponent(plant, 'energy')!.current = 60

    world.GetComponent(herb, 'position')!.x = 80
    const herb2 = SpawnHerbivore(world, 80.5, 10)
    world.GetComponent(herb2, 'energy')!.current = 50

    grid.Rebuild(world)
    FeedingSystem(world, grid, 1.0)

    expect(world.GetComponent(herb, 'energy')!.current).toBe(50)
    expect(world.GetComponent(herb2, 'energy')!.current).toBe(50)
    expect(world.GetComponent(pred1, 'energy')!.current).toBe(50)

    expect(world.GetComponent(pred2, 'energy')!.current).toBe(50)
    expect(world.GetComponent(predNearPlant, 'energy')!.current).toBe(50)
    expect(world.GetComponent(plant, 'energy')!.current).toBe(60)
  })

  it('не допускает отрицательной энергии жертвы и превышения максимума при нескольких потребителях', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)

    const plant = SpawnPlant(world, 20, 20)
    world.GetComponent(plant, 'energy')!.current = 15

    const herb1 = SpawnHerbivore(world, 20.5, 20)
    const herb2 = SpawnHerbivore(world, 19.5, 20)

    const e1 = world.GetComponent(herb1, 'energy')!
    e1.max = 100
    e1.current = 95

    const e2 = world.GetComponent(herb2, 'energy')!
    e2.max = 100
    e2.current = 50

    world.GetComponent(herb1, 'diet')!.eatRate = 30
    world.GetComponent(herb2, 'diet')!.eatRate = 30

    const totalBefore = 15 + 95 + 50

    grid.Rebuild(world)
    FeedingSystem(world, grid, 1.0)

    const plantAfter = world.GetComponent(plant, 'energy')!.current
    expect(plantAfter).toBeGreaterThanOrEqual(0)
    expect(e1.current).toBeLessThanOrEqual(e1.max)
    expect(e2.current).toBeLessThanOrEqual(e2.max)
    expect(plantAfter + e1.current + e2.current).toBeCloseTo(totalBefore)
  })
})

describe('Границы мира', () => {
  it('удерживает организмы в пределах мира при попытке выйти за любую из четырёх границ', () => {
    const world = new World<ComponentMap>()
    const width = 100
    const height = 80

    const cases = [
      { x: 1, y: 40, vx: -50, vy: 0 },   
      { x: 99, y: 40, vx: 50, vy: 0 },   
      { x: 50, y: 1, vx: 0, vy: -50 },   
      { x: 50, y: 79, vx: 0, vy: 50 },   
    ]

    const ids = cases.map((c) => {
      const id = world.CreateEntity()
      world.AddComponent(id, 'position', { x: c.x, y: c.y })
      world.AddComponent(id, 'velocity', { vx: c.vx, vy: c.vy })
      world.AddComponent(id, 'movement', {
        speed: 50,
        energyCostPerMeter: 0,
        wanderAngle: 0,
        wanderTimer: 10,
      })
      return id
    })

    MovementSystem(world, width, height, 1.0)

    expect(world.GetComponent(ids[0], 'position')).toEqual({ x: 0, y: 40 })
    expect(world.GetComponent(ids[1], 'position')).toEqual({ x: 100, y: 40 })
    expect(world.GetComponent(ids[2], 'position')).toEqual({ x: 50, y: 0 })
    expect(world.GetComponent(ids[3], 'position')).toEqual({ x: 50, y: 80 })
  })
})

describe('Бегство от опасности', () => {
  it('убегает в противоположную сторону от одной и нескольких угроз', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)
    const rng = new Rng(1)

    const herb = SpawnHerbivore(world, 50, 50)
    const fleeSpeed = world.GetComponent(herb, 'flee')!.fleeSpeed

    SpawnPredator(world, 45, 50)
    SpawnPredator(world, 50, 45)

    grid.Rebuild(world)
    BehaviorSystem(world, grid, rng, 0.05)

    const vel = world.GetComponent(herb, 'velocity')!
    expect(vel.vx).toBeGreaterThan(0)
    expect(vel.vy).toBeGreaterThan(0)
    expect(Math.hypot(vel.vx, vel.vy)).toBeCloseTo(fleeSpeed)
  })

  it('корректно обрабатывает нулевой результирующий вектор и совпадение координат с угрозой', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)
    const rng = new Rng(7)

    const herbSym = SpawnHerbivore(world, 30, 30)
    const fleeSpeed = world.GetComponent(herbSym, 'flee')!.fleeSpeed
    SpawnPredator(world, 25, 30)
    SpawnPredator(world, 35, 30)

    const herbSame = SpawnHerbivore(world, 80, 80)
    SpawnPredator(world, 80, 80)

    grid.Rebuild(world)
    BehaviorSystem(world, grid, rng, 0.05)

    for (const id of [herbSym, herbSame]) {
      const vel = world.GetComponent(id, 'velocity')!
      expect(Number.isFinite(vel.vx)).toBe(true)
      expect(Number.isFinite(vel.vy)).toBe(true)
      expect(Math.hypot(vel.vx, vel.vy)).toBeCloseTo(fleeSpeed)
    }
  })
})

describe('Размножение и мутации', () => {
  it('не размножается при нехватке энергии или до истечения интервала', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)
    const rng = new Rng(10)

    const herb = SpawnHerbivore(world, 50, 50)
    const energy = world.GetComponent(herb, 'energy')!
    const repro = world.GetComponent(herb, 'reproduction')!

    energy.current = energy.max * repro.energyTresholdRatio - 10
    repro.timeSinceLast = repro.cooldown + 1
    grid.Rebuild(world)
    ReproductionSystem(world, grid, rng, 100, 100, 0, 0.1)
    expect(world.GetEntityCount()).toBe(1)

    energy.current = energy.max
    repro.timeSinceLast = 0
    ReproductionSystem(world, grid, rng, 100, 100, 0, 0.1)
    expect(world.GetEntityCount()).toBe(1)
  })

  it('корректно выполняет деление (division) и рождение (birth) без создания энергии', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)
    const rng = new Rng(20)

    const plant = SpawnPlant(world, 20, 20)
    world.GetComponent(plant, 'energy')!.current = 90
    world.GetComponent(plant, 'reproduction')!.timeSinceLast = 100

    grid.Rebuild(world)
    ReproductionSystem(world, grid, rng, 100, 100, 0, 0.1)
    world.Flush()

    expect(world.IsAlive(plant)).toBe(false)
    const plantChildren = world.Query('photosynthesis')
    expect(plantChildren.length).toBe(2)
    const plantEnergySum = plantChildren.reduce(
      (sum, id) => sum + world.GetComponent(id, 'energy')!.current,
      0,
    )
    expect(plantEnergySum).toBeCloseTo(90)

    const herb = SpawnHerbivore(world, 70, 70)
    world.GetComponent(herb, 'energy')!.current = 140
    world.GetComponent(herb, 'reproduction')!.timeSinceLast = 100

    grid.Rebuild(world)
    ReproductionSystem(world, grid, rng, 100, 100, 0, 0.1)
    world.Flush()

    expect(world.IsAlive(herb)).toBe(true)
    const herbs = world.Query('flee')
    expect(herbs.length).toBe(2)
    const herbEnergySum = herbs.reduce(
      (sum, id) => sum + world.GetComponent(id, 'energy')!.current,
      0,
    )
    expect(herbEnergySum).toBeCloseTo(140)
  })

  it('откладывает размножение без траты энергии при нарушении minSpacing', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)
    const rng = new Rng(30)

    const plant = SpawnPlant(world, 50, 50)
    const repro = world.GetComponent(plant, 'reproduction')!
    repro.spawnRadius = 3
    repro.minSpacing = 10 
    repro.timeSinceLast = 100
    world.GetComponent(plant, 'energy')!.current = 90

    const neighbor = SpawnPlant(world, 51, 50)
    world.GetComponent(neighbor, 'energy')!.current = 10

    grid.Rebuild(world)
    ReproductionSystem(world, grid, rng, 100, 100, 0, 0.1)
    world.Flush()

    expect(world.IsAlive(plant)).toBe(true)
    expect(world.GetComponent(plant, 'energy')!.current).toBe(90)
    expect(world.Query('photosynthesis').length).toBe(2)
  })

  it('создаёт мутировавшего подвижного потомка, не меняя родителя, и включает его в движение', () => {
    const world = new World<ComponentMap>()
    const grid = new SpatialGrid(100, 100, 10)
    const rng = new Rng(42)

    const parent = SpawnPlant(world, 50, 50)
    const repro = world.GetComponent(parent, 'reproduction')!
    repro.mode = 'birth' 
    repro.offspringCount = 1
    repro.energyTransferRatio = 0.5
    repro.minSpacing = undefined
    repro.timeSinceLast = 100
    world.GetComponent(parent, 'energy')!.current = 90

    grid.Rebuild(world)
    ReproductionSystem(world, grid, rng, 100, 100, 1.0, 0.1)
    world.Flush()

    expect(world.HasComponent(parent, 'movement')).toBe(false)
    expect(world.HasComponent(parent, 'velocity')).toBe(false)

    const children = world.Query('photosynthesis').filter((id) => id !== parent)
    expect(children.length).toBe(1)
    const child = children[0]

    expect(world.HasComponent(child, 'movement')).toBe(true)
    expect(world.HasComponent(child, 'velocity')).toBe(true)
    expect(world.GetComponent(child, 'foodSource')?.type).toBe('plant')

    const startPos = { ...world.GetComponent(child, 'position')! }
    BehaviorSystem(world, grid, rng, 0.5)
    MovementSystem(world, 100, 100, 0.5)
    const endPos = world.GetComponent(child, 'position')!

    expect(Math.hypot(endPos.x - startPos.x, endPos.y - startPos.y)).toBeGreaterThan(0)
  })
})