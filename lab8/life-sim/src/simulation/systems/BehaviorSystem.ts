import type { EntityID } from '../../ecs/World'
import type { SimWorld } from '../Components'
import { Rng } from '../Rng'
import { CanEat } from '../Rules'
import { SpatialGrid } from '../SpatialGrid'

const WANDER_INTERVAL_MIN = 1.5
const WANDER_INTERVAL_MAX = 4.0
const EPS = 1e-6

function BehaviorSystem(
  world: SimWorld,
  grid: SpatialGrid,
  rng: Rng,
  dt: number,
): void {
  for (const id of world.Query('position', 'velocity', 'movement')) {
    const pos = world.GetComponent(id, 'position')!
    const vel = world.GetComponent(id, 'velocity')!
    const movement = world.GetComponent(id, 'movement')!

    if (TryFlee(world, grid, rng, id, pos.x, pos.y, vel)) {
      continue
    }

    if (TrySeekFood(world, grid, id, pos.x, pos.y, movement.speed, vel)) {
      continue
    }

    movement.wanderTimer -= dt
    if (movement.wanderTimer <= 0) {
      movement.wanderAngle = rng.Range(0, Math.PI * 2)
      movement.wanderTimer = rng.Range(WANDER_INTERVAL_MIN, WANDER_INTERVAL_MAX)
    }

    vel.vx = Math.cos(movement.wanderAngle) * movement.speed
    vel.vy = Math.sin(movement.wanderAngle) * movement.speed
  }
}

function TryFlee(
  world: SimWorld,
  grid: SpatialGrid,
  rng: Rng,
  id: EntityID,
  x: number,
  y: number,
  vel: { vx: number; vy: number },
): boolean {
  const flee = world.GetComponent(id, 'flee')
  if (!flee) return false

  const neighbors = grid.QueryRadius(world, x, y, flee.detectRadius, id)

  let sumX = 0
  let sumY = 0
  let threatCount = 0
  let nearestDistSq = Infinity
  let nearestX = x
  let nearestY = y

  for (const otherId of neighbors) {
    if (!CanEat(world, otherId, id)) continue

    const otherPos = world.GetComponent(otherId, 'position')!
    sumX += otherPos.x
    sumY += otherPos.y
    threatCount++

    const dx = otherPos.x - x
    const dy = otherPos.y - y
    const distSq = dx * dx + dy * dy
    if (distSq < nearestDistSq) {
      nearestDistSq = distSq
      nearestX = otherPos.x
      nearestY = otherPos.y
    }
  }

  if (threatCount === 0) return false

  let awayX = x - sumX / threatCount
  let awayY = y - sumY / threatCount
  let len = Math.hypot(awayX, awayY)

  if (len < EPS) {
    awayX = x - nearestX
    awayY = y - nearestY
    len = Math.hypot(awayX, awayY)
  }

  if (len < EPS) {
    const angle = rng.Range(0, Math.PI * 2)
    vel.vx = Math.cos(angle) * flee.fleeSpeed
    vel.vy = Math.sin(angle) * flee.fleeSpeed
    return true
  }

  vel.vx = (awayX / len) * flee.fleeSpeed
  vel.vy = (awayY / len) * flee.fleeSpeed
  return true
}

function TrySeekFood(
  world: SimWorld,
  grid: SpatialGrid,
  id: EntityID,
  x: number,
  y: number,
  speed: number,
  vel: { vx: number; vy: number },
): boolean {
  const diet = world.GetComponent(id, 'diet')
  const energy = world.GetComponent(id, 'energy')
  if (!diet || !energy || energy.current >= energy.max) {
    return false
  }

  const neighbors = grid.QueryRadius(world, x, y, diet.detectRadius, id)
  let nearestDistSq = Infinity
  let targetX = 0
  let targetY = 0
  let found = false

  for (const otherId of neighbors) {
    if (!CanEat(world, id, otherId)) continue

    const otherPos = world.GetComponent(otherId, 'position')!
    const dx = otherPos.x - x
    const dy = otherPos.y - y
    const distSq = dx * dx + dy * dy

    if (distSq < nearestDistSq) {
      nearestDistSq = distSq
      targetX = otherPos.x
      targetY = otherPos.y
      found = true
    }
  }

  if (!found) return false

  if (nearestDistSq <= diet.eatRadius * diet.eatRadius) {
    vel.vx = 0
    vel.vy = 0
    return true
  }

  const dx = targetX - x
  const dy = targetY - y
  const dist = Math.hypot(dx, dy)

  vel.vx = (dx / dist) * speed
  vel.vy = (dy / dist) * speed
  return true
}

export {
  BehaviorSystem,
}