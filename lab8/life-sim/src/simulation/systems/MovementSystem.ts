import type { SimWorld } from '../Components'

function MovementSystem(
  world: SimWorld,
  worldWidth: number,
  worldHeight: number,
  dt: number,
): void {
  for (const id of world.Query('position', 'velocity', 'movement')) {
    const pos = world.GetComponent(id, 'position')!
    const vel = world.GetComponent(id, 'velocity')!
    const movement = world.GetComponent(id, 'movement')!

    const oldX = pos.x
    const oldY = pos.y

    pos.x = Clamp(oldX + vel.vx * dt, 0, worldWidth)
    pos.y = Clamp(oldY + vel.vy * dt, 0, worldHeight)

    const energy = world.GetComponent(id, 'energy')
    if (energy) {
      const distance = Math.hypot(pos.x - oldX, pos.y - oldY)
      energy.current = Math.max(0, energy.current - distance * movement.energyCostPerMeter)
    }
  }
}

function Clamp(value: number, min: number, max: number): number {
  if (value < min) return min
  if (value > max) return max
  return value
}

export {
    MovementSystem,
}