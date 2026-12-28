import type { SimWorld } from '../Components'

function PhotosynthesisSystem(world: SimWorld, dt: number): void {
  for (const id of world.Query('energy', 'photosynthesis')) {
    const energy = world.GetComponent(id, 'energy')!
    const photo = world.GetComponent(id, 'photosynthesis')!

    energy.current = Math.min(energy.max, energy.current + photo.rate * dt)
  }
}

export {
    PhotosynthesisSystem,
}