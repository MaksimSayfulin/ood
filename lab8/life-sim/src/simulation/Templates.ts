import type { EntityID } from "../ecs/World"
import type { SimWorld } from "./Components"
import { SIM_CONFIG } from "./Config"

type TemplateName = 'plant' | 'herbivore' | 'predator'

function SpawnPlant(world: SimWorld, x: number, y: number): EntityID {
    const cfg = SIM_CONFIG.plant
    const id = world.CreateEntity()

    world.AddComponent(id, 'position', {x, y})
    world.AddComponent(id, 'energy', {current: cfg.initialEnergy, max: cfg.maxEnergy})
    world.AddComponent(id, 'photosynthesis', {rate: cfg.photosynthesisRate})
    world.AddComponent(id, 'metabolism', {rate: cfg.metabolismRate})
    world.AddComponent(id, 'foodSource', {type: 'plant'})
    world.AddComponent(id, 'reproduction', {
        mode: 'division',
        energyTresholdRatio: cfg.reproduction.energyThresholdRation,
        cooldown: cfg.reproduction.cooldown,
        timeSinceLast: 0,
        offspringCount: cfg.reproduction.offspringCount,
        spawnRadius: cfg.reproduction.spawnRadius,
        energyTransferRatio: 1,
        minSpacing: cfg.reproduction.minSpacing,
    })
    world.AddComponent(id, 'renderable', {shape: 'triangle', radius: cfg.radius})

    return id
}

function SpawnHerbivore(world: SimWorld, x: number, y: number): EntityID {
    const cfg = SIM_CONFIG.herbivore
    const id = world.CreateEntity()

    world.AddComponent(id, 'position', { x, y })
    world.AddComponent(id, 'velocity', { vx: 0, vy: 0 })
    world.AddComponent(id, 'energy', { current: cfg.initialEnergy, max: cfg.maxEnergy })
    world.AddComponent(id, 'movement', {
        speed: cfg.speed,
        energyCostPerMeter: cfg.energyCostPerMeter,
        wanderAngle: 0,
        wanderTimer: 0,
    })
    world.AddComponent(id, 'metabolism', { rate: cfg.metabolismRate })
    world.AddComponent(id, 'foodSource', { type: 'animal' })
    world.AddComponent(id, 'diet', {
        eatsPlant: true,
        eatsAnimal: false,
        ...cfg.diet,
    })
    world.AddComponent(id, 'flee', { ...cfg.flee })
    world.AddComponent(id, 'reproduction', {
        mode: 'birth',
        energyTresholdRatio: cfg.reproduction.energyThresholdRatio,
        cooldown: cfg.reproduction.cooldown,
        timeSinceLast: 0,
        offspringCount: cfg.reproduction.offspringCount,
        spawnRadius: cfg.reproduction.spawnRadius,
        energyTransferRatio: cfg.reproduction.energyTransferRatio,
    })
    world.AddComponent(id, 'renderable', { shape: 'square', radius: cfg.radius })

    return id
}

function SpawnPredator(world: SimWorld, x: number, y: number): EntityID {
  const cfg = SIM_CONFIG.predator
  const id = world.CreateEntity()

  world.AddComponent(id, 'position', { x, y })
  world.AddComponent(id, 'velocity', { vx: 0, vy: 0 })
  world.AddComponent(id, 'energy', { current: cfg.initialEnergy, max: cfg.maxEnergy })
  world.AddComponent(id, 'movement', {
    speed: cfg.speed,
    energyCostPerMeter: cfg.energyCostPerMeter,
    wanderAngle: 0,
    wanderTimer: 0,
  })
  world.AddComponent(id, 'metabolism', { rate: cfg.metabolismRate })
  world.AddComponent(id, 'foodSource', { type: 'animal' })
  world.AddComponent(id, 'diet', {
    eatsPlant: false,
    eatsAnimal: true,
    ...cfg.diet,
  })
  world.AddComponent(id, 'reproduction', {
    mode: 'birth',
    energyTresholdRatio: cfg.reproduction.energyThresholdRatio,
    cooldown: cfg.reproduction.cooldown,
    timeSinceLast: 0,
    offspringCount: cfg.reproduction.offspringCount,
    spawnRadius: cfg.reproduction.spawnRadius,
    energyTransferRatio: cfg.reproduction.energyTransferRatio,
  })
  world.AddComponent(id, 'renderable', { shape: 'square', radius: cfg.radius })

  return id
}

function SpawnByTemplate(
    world: SimWorld,
    template: TemplateName,
    x: number,
    y: number,
): EntityID {
    switch (template) {
        case 'plant':
            return SpawnPlant(world, x, y)
        case 'herbivore':
            return SpawnHerbivore(world, x, y)
        case 'predator':
            return SpawnPredator(world, x, y)
    }
}

export {
    SpawnByTemplate,
    SpawnHerbivore,
    SpawnPlant,
    SpawnPredator,
}

export type {
    TemplateName,
}