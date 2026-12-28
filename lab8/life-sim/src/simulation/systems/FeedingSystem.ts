import type { EntityID } from '../../ecs/World'
import type { SimWorld } from '../Components'
import { CanEat } from '../Rules'
import { SpatialGrid } from '../SpatialGrid'

function FeedingSystem(
  world: SimWorld,
  grid: SpatialGrid,
  dt: number,
): void {
  for (const id of world.Query('position', 'energy', 'diet')) {
    const energy = world.GetComponent(id, 'energy')!
    const freeCapacity = energy.max - energy.current
    if (freeCapacity <= 0 || energy.current <= 0) continue

    const pos = world.GetComponent(id, 'position')!
    const diet = world.GetComponent(id, 'diet')!

    const neighbors = grid.QueryRadius(world, pos.x, pos.y, diet.eatRadius, id)

    let targetId: EntityID | undefined
    let nearestDistSq = Infinity

    for (const otherId of neighbors) {
      if (!CanEat(world, id, otherId)) continue

      const otherPos = world.GetComponent(otherId, 'position')!
      const dx = otherPos.x - pos.x
      const dy = otherPos.y - pos.y
      const distSq = dx * dx + dy * dy

      if (distSq < nearestDistSq) {
        nearestDistSq = distSq
        targetId = otherId
      }
    }

    if (targetId === undefined) continue

    const targetEnergy = world.GetComponent(targetId, 'energy')!
    const transfer = Math.min(
      diet.eatRate * dt,
      targetEnergy.current,
      freeCapacity,
    )

    if (transfer > 0) {
      targetEnergy.current -= transfer
      energy.current += transfer
    }
  }
}

export {
    FeedingSystem,
}