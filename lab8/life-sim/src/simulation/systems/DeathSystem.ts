import type { SimWorld } from '../Components'

function DeathSystem(world: SimWorld): void {
  for (const id of world.Query('energy')) {
    const energy = world.GetComponent(id, 'energy')!
    if (energy.current <= 0) {
      world.DestroyEntity(id)
    }
  }
}

export {
    DeathSystem,
}