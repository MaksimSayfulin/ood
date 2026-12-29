import { World } from '../ecs/World'
import type { ComponentMap, SimWorld } from './Components'
import { SIM_CONFIG } from './Config'
import { Rng } from './Rng'
import { SpatialGrid } from './SpatialGrid'
import { SpawnHerbivore, SpawnPlant, SpawnPredator } from './Templates'
import { PhotosynthesisSystem } from './systems/PhotosynthesisSystem'
import { MetabolismSystem } from './systems/MetabolismSystem'
import { DeathSystem } from './systems/DeathSystem'
import { BehaviorSystem } from './systems/BehaviorSystem'
import { MovementSystem } from './systems/MovementSystem'
import { FeedingSystem } from './systems/FeedingSystem'
import { ReproductionSystem } from './systems/ReproductionSystem'
import { SystemRegistry } from './SystemRegistry'

interface SimulationStats {
  time: number
  total: number
  photosynthesizing: number
  plantEaters: number
  animalEaters: number
  mobile: number
}

interface InitialCounts {
  plants: number
  herbivores: number
  predators: number
}

class Simulation {
  world: SimWorld
  grid: SpatialGrid
  rng: Rng

  readonly width: number
  readonly height: number
  readonly fixedDt: number
  readonly systems = new SystemRegistry()
  mutationProbability: number
  time = 0

  constructor(options?: {
    width?: number
    height?: number
    cellSize?: number
    fixedDt?: number
    seed?: number
    mutationProbability?: number
  }) {
    this.width = options?.width ?? SIM_CONFIG.worldWidth
    this.height = options?.height ?? SIM_CONFIG.worldHeight
    this.fixedDt = options?.fixedDt ?? SIM_CONFIG.fixedDt
    this.mutationProbability =
      options?.mutationProbability ?? SIM_CONFIG.mutationProbability

    this.world = new World<ComponentMap>()
    this.grid = new SpatialGrid(
      this.width,
      this.height,
      options?.cellSize ?? SIM_CONFIG.cellSize,
    )
    this.rng = new Rng(options?.seed ?? 42)

    this.RegisterDefaultSystems()
  }

  private RegisterDefaultSystems(): void {
    this.systems.Register('PhotosynthesisSystem', 10, (ctx) => {
      PhotosynthesisSystem(ctx.world, ctx.dt)
    })

    this.systems.Register('MetabolismSystem', 20, (ctx) => {
      MetabolismSystem(ctx.world, ctx.dt)
    })

    this.systems.Register('BehaviorSystem', 30, (ctx) => {
      BehaviorSystem(ctx.world, ctx.grid, ctx.rng, ctx.dt)
    })

    this.systems.Register('MovementSystem', 40, (ctx) => {
      MovementSystem(ctx.world, ctx.width, ctx.height, ctx.dt)
      ctx.grid.Rebuild(ctx.world)
    })

    this.systems.Register('FeedingSystem', 50, (ctx) => {
      FeedingSystem(ctx.world, ctx.grid, ctx.dt)
    })

    this.systems.Register('DeathSystem', 60, (ctx) => {
      DeathSystem(ctx.world)
      ctx.world.Flush()
    })

    this.systems.Register('ReproductionSystem', 70, (ctx) => {
      ReproductionSystem(
        ctx.world,
        ctx.grid,
        ctx.rng,
        ctx.width,
        ctx.height,
        this.mutationProbability,
        ctx.dt,
      )
      ctx.world.Flush()
    })
  }

  Reset(counts: InitialCounts, seed?: number): void {
    this.world = new World<ComponentMap>()
    this.time = 0
    if (seed !== undefined) {
      this.rng = new Rng(seed)
    }

    for (let i = 0; i < counts.plants; i++) {
      SpawnPlant(this.world, this.rng.Range(0, this.width), this.rng.Range(0, this.height))
    }
    for (let i = 0; i < counts.herbivores; i++) {
      SpawnHerbivore(this.world, this.rng.Range(0, this.width), this.rng.Range(0, this.height))
    }
    for (let i = 0; i < counts.predators; i++) {
      SpawnPredator(this.world, this.rng.Range(0, this.width), this.rng.Range(0, this.height))
    }

    this.grid.Rebuild(this.world)
  }

  Step(dt: number = this.fixedDt): void {
    this.grid.Rebuild(this.world)

    this.systems.RunAll({
      world: this.world,
      grid: this.grid,
      rng: this.rng,
      width: this.width,
      height: this.height,
      dt,
    })

    // Финальный Flush на случай, если динамическая система с order > 70 удалила сущности
    this.world.Flush()
    this.time += dt
  }

  GetStats(): SimulationStats {
    let plantEaters = 0
    let animalEaters = 0

    for (const id of this.world.Query('diet')) {
      const diet = this.world.GetComponent(id, 'diet')!
      if (diet.eatsPlant) plantEaters++
      if (diet.eatsAnimal) animalEaters++
    }

    return {
      time: this.time,
      total: this.world.GetEntityCount(),
      photosynthesizing: this.world.Query('photosynthesis').length,
      plantEaters,
      animalEaters,
      mobile: this.world.Query('movement').length,
    }
  }
}

export {
  Simulation,
}

export type {
  InitialCounts,
  SimulationStats,
}