import type { EntityID } from '../ecs/World'
import type { SimWorld } from './Components'

function CanEat(world: SimWorld, eaterId: EntityID, targetId: EntityID): boolean {
  if (eaterId === targetId) return false

  const diet = world.GetComponent(eaterId, 'diet')
  const targetFood = world.GetComponent(targetId, 'foodSource')
  const targetEnergy = world.GetComponent(targetId, 'energy')

  if (!diet || !targetFood || !targetEnergy || targetEnergy.current <= 0) {
    return false
  }

  if (targetFood.type === 'plant' && diet.eatsPlant) {
    return true
  }

  if (targetFood.type === 'animal' && diet.eatsAnimal) {
    const targetDiet = world.GetComponent(targetId, 'diet')
    if (!targetDiet?.eatsAnimal) {
      return true
    }
  }

  return false
}

export {
    CanEat,
}