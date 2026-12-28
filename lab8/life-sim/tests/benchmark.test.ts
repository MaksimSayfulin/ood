import { describe, it, expect } from 'vitest'
import { Simulation } from '../src/simulation/Simulation'

const WORLD_WIDTH = 500
const WORLD_HEIGHT = 500
const CELL_SIZE = 15
const FIXED_DT = 0.05
const WARMUP_STEPS = 5

const SCENARIOS = [
  { total: 100, steps: 50 },
  { total: 1_000, steps: 50 },
  { total: 10_000, steps: 20 },
]

function RunBenchmark(total: number, steps: number): { avgMs: number; actualCount: number } {
  const plants = Math.round(total * 0.5)
  const herbivores = Math.round(total * 0.35)
  const predators = total - plants - herbivores

  const sim = new Simulation({
    width: WORLD_WIDTH,
    height: WORLD_HEIGHT,
    cellSize: CELL_SIZE,
    fixedDt: FIXED_DT,
    seed: 12345,
  })

  sim.Reset({ plants, herbivores, predators }, 12345)

  for (const id of sim.world.Query('energy')) {
    const energy = sim.world.GetComponent(id, 'energy')!
    energy.max = 1_000_000
    energy.current = 500_000
  }
  for (const id of sim.world.Query('reproduction')) {
    const repro = sim.world.GetComponent(id, 'reproduction')!
    repro.cooldown = 1_000_000
  }

  for (let i = 0; i < WARMUP_STEPS; i++) {
    sim.Step(FIXED_DT)
  }

  const start = performance.now()
  for (let i = 0; i < steps; i++) {
    sim.Step(FIXED_DT)
  }
  const elapsedMs = performance.now() - start

  return {
    avgMs: elapsedMs / steps,
    actualCount: sim.world.GetEntityCount(),
  }
}

describe('Бенчмарк производительности симуляции', () => {
  it('измеряет среднее время шага для 100, 1 000 и 10 000 организмов', () => {
    console.log(`Условия измерения:`)
    console.log(`- Мир: ${WORLD_WIDTH} x ${WORLD_HEIGHT} м, ячейка SpatialGrid: ${CELL_SIZE} м, dt: ${FIXED_DT} с`)
    console.log(`- Состав: 50% растения, 35% травоядные, 15% хищники (без отрисовки)\n`)

    console.log('| Количество организмов | Среднее время выполнения шага, мс |')
    console.log('| :---: | :---: |')

    for (const { total, steps } of SCENARIOS) {
      const { avgMs, actualCount } = RunBenchmark(total, steps)
      console.log(`| ${actualCount} | ${avgMs.toFixed(3)} |`)
      expect(actualCount).toBe(total)
    }
  }, 30_000)
})