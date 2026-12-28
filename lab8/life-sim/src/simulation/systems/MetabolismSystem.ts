import type { SimWorld } from '../Components'

function MetabolismSystem(world: SimWorld, dt: number): void {
  for (const id of world.Query('energy', 'metabolism')) {
    const energy = world.GetComponent(id, 'energy')!
    const metabolism = world.GetComponent(id, 'metabolism')!

    energy.current = Math.max(0, energy.current - metabolism.rate * dt)
  }
}

export {
    MetabolismSystem,
}