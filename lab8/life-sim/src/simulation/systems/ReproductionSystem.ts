import type { EntityID } from '../../ecs/World'
import type { Position, SimWorld } from '../Components'
import { SIM_CONFIG } from '../Config'
import { Rng } from '../Rng'
import { SpatialGrid } from '../SpatialGrid'

const MAX_PLACEMENT_ATTEMPTS = 15

function ReproductionSystem(
  world: SimWorld,
  grid: SpatialGrid,
  rng: Rng,
  worldWidth: number,
  worldHeight: number,
  mutationProbability: number,
  dt: number,
): void {
  const candidates = world.Query('position', 'energy', 'reproduction')

  for (const parentId of candidates) {
    const energy = world.GetComponent(parentId, 'energy')!
    const repro = world.GetComponent(parentId, 'reproduction')!

    repro.timeSinceLast += dt

    if (
      energy.current < energy.max * repro.energyTresholdRatio ||
      repro.timeSinceLast < repro.cooldown ||
      repro.offspringCount <= 0
    ) {
      continue
    }

    const parentPos = world.GetComponent(parentId, 'position')!
    const excludeParentFromSpacing = repro.mode === 'division' ? parentId : undefined

    const spawnPositions = FindOffspringPositions(
      world,
      grid,
      rng,
      parentPos,
      repro.offspringCount,
      repro.spawnRadius,
      repro.minSpacing,
      excludeParentFromSpacing,
      worldWidth,
      worldHeight,
    )

    if (!spawnPositions) continue

    let offspringEnergy: number
    if (repro.mode === 'division') {
      offspringEnergy = energy.current / repro.offspringCount
    } else {
      const totalTransfer = energy.current * repro.energyTransferRatio
      energy.current -= totalTransfer
      repro.timeSinceLast = 0
      offspringEnergy = totalTransfer / repro.offspringCount
    }

    for (const pos of spawnPositions) {
      const childId = CloneWithOffspringState(world, parentId, pos, offspringEnergy)

      if (rng.Chance(mutationProbability)) {
        ApplyMutation(world, childId, rng)
      }

      grid.Insert(childId, pos.x, pos.y)
    }

    if (repro.mode === 'division') {
      world.DestroyEntity(parentId)
    }
  }
}

function FindOffspringPositions(
  world: SimWorld,
  grid: SpatialGrid,
  rng: Rng,
  origin: Position,
  count: number,
  spawnRadius: number,
  minSpacing: number | undefined,
  excludeId: EntityID | undefined,
  worldWidth: number,
  worldHeight: number,
): Position[] | null {
  const placed: Position[] = []
  const minSpacingSq = minSpacing ? minSpacing * minSpacing : 0

  for (let i = 0; i < count; i++) {
    let foundPos: Position | null = null

    for (let attempt = 0; attempt < MAX_PLACEMENT_ATTEMPTS; attempt++) {
      const angle = rng.Range(0, Math.PI * 2)
      const dist = rng.Range(minSpacing ?? 0.5, spawnRadius)
      const x = Clamp(origin.x + Math.cos(angle) * dist, 0, worldWidth)
      const y = Clamp(origin.y + Math.sin(angle) * dist, 0, worldHeight)

      if (!minSpacing) {
        foundPos = { x, y }
        break
      }

      const tooCloseToSibling = placed.some((p) => {
        const dx = p.x - x
        const dy = p.y - y
        return dx * dx + dy * dy < minSpacingSq
      })
      if (tooCloseToSibling) continue

      const nearby = grid.QueryRadius(world, x, y, minSpacing, excludeId)
      const tooCloseToPlant = nearby.some(
        (id) => world.GetComponent(id, 'foodSource')?.type === 'plant',
      )
      if (!tooCloseToPlant) {
        foundPos = { x, y }
        break
      }
    }

    if (!foundPos) return null
    placed.push(foundPos)
  }

  return placed
}

function CloneWithOffspringState(
  world: SimWorld,
  parentId: EntityID,
  pos: Position,
  offspringEnergy: number,
): EntityID {
  const childId = world.CreateEntity()

  world.AddComponent(childId, 'position', { x: pos.x, y: pos.y })

  const parentEnergy = world.GetComponent(parentId, 'energy')!
  world.AddComponent(childId, 'energy', {
    current: Math.min(parentEnergy.max, offspringEnergy),
    max: parentEnergy.max,
  })

  const movement = world.GetComponent(parentId, 'movement')
  if (movement) {
    world.AddComponent(childId, 'movement', {
      speed: movement.speed,
      energyCostPerMeter: movement.energyCostPerMeter,
      wanderAngle: 0,
      wanderTimer: 0,
    })
    world.AddComponent(childId, 'velocity', { vx: 0, vy: 0 })
  }

  const metabolism = world.GetComponent(parentId, 'metabolism')
  if (metabolism) world.AddComponent(childId, 'metabolism', { ...metabolism })

  const photo = world.GetComponent(parentId, 'photosynthesis')
  if (photo) world.AddComponent(childId, 'photosynthesis', { ...photo })

  const foodSource = world.GetComponent(parentId, 'foodSource')
  if (foodSource) world.AddComponent(childId, 'foodSource', { ...foodSource })

  const diet = world.GetComponent(parentId, 'diet')
  if (diet) world.AddComponent(childId, 'diet', { ...diet })

  const flee = world.GetComponent(parentId, 'flee')
  if (flee) world.AddComponent(childId, 'flee', { ...flee })

  const repro = world.GetComponent(parentId, 'reproduction')
  if (repro) {
    world.AddComponent(childId, 'reproduction', { ...repro, timeSinceLast: 0 })
  }

  const renderable = world.GetComponent(parentId, 'renderable')
  if (renderable) world.AddComponent(childId, 'renderable', { ...renderable })

  return childId
}

function ApplyMutation(world: SimWorld, childId: EntityID, rng: Rng): void {
  if (!world.HasComponent(childId, 'movement')) {
    world.AddComponent(childId, 'movement', {
      speed: SIM_CONFIG.mutatedMovement.speed,
      energyCostPerMeter: SIM_CONFIG.mutatedMovement.energyCostPerMeter,
      wanderAngle: rng.Range(0, Math.PI * 2),
      wanderTimer: 0,
    })
    world.AddComponent(childId, 'velocity', { vx: 0, vy: 0 })
  }
}

function Clamp(value: number, min: number, max: number): number {
  if (value < min) return min
  if (value > max) return max
  return value
}

export {
  ReproductionSystem,
}