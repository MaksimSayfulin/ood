import type { EntityID } from '../ecs/World'
import type { SimWorld } from './Components'

export class SpatialGrid {
  readonly cols: number
  readonly rows: number
  readonly cellSize: number
  private cells: EntityID[][]

  constructor(worldWidth: number, worldHeight: number, cellSize: number) {
    this.cellSize = cellSize;
    this.cols = Math.max(1, Math.ceil(worldWidth / cellSize))
    this.rows = Math.max(1, Math.ceil(worldHeight / cellSize))
    this.cells = Array.from({ length: this.cols * this.rows }, () => [])
  }

  Clear(): void {
    for (let i = 0; i < this.cells.length; i++) {
      this.cells[i].length = 0
    }
  }

  Insert(id: EntityID, x: number, y: number): void {
    const col = this.ClampCol(Math.floor(x / this.cellSize))
    const row = this.ClampRow(Math.floor(y / this.cellSize))
    this.cells[row * this.cols + col].push(id)
  }

  Rebuild(world: SimWorld): void {
    this.Clear()
    for (const id of world.Query('position')) {
      const pos = world.GetComponent(id, 'position')!
      this.Insert(id, pos.x, pos.y)
    }
  }

  QueryRadius(
    world: SimWorld,
    x: number,
    y: number,
    radius: number,
    excludeId?: EntityID,
  ): EntityID[] {
    const minCol = this.ClampCol(Math.floor((x - radius) / this.cellSize))
    const maxCol = this.ClampCol(Math.floor((x + radius) / this.cellSize))
    const minRow = this.ClampRow(Math.floor((y - radius) / this.cellSize))
    const maxRow = this.ClampRow(Math.floor((y + radius) / this.cellSize))

    const radiusSq = radius * radius
    const result: EntityID[] = []

    for (let row = minRow; row <= maxRow; row++) {
      const rowOffset = row * this.cols
      for (let col = minCol; col <= maxCol; col++) {
        const cell = this.cells[rowOffset + col]
        for (let i = 0; i < cell.length; i++) {
          const id = cell[i]
          if (id === excludeId) continue

          const pos = world.GetComponent(id, 'position')
          if (!pos) continue

          const dx = pos.x - x
          const dy = pos.y - y
          if (dx * dx + dy * dy <= radiusSq) {
            result.push(id)
          }
        }
      }
    }

    return result
  }

  private ClampCol(col: number): number {
    if (col < 0) return 0
    if (col >= this.cols) return this.cols - 1
    return col
  }

  private ClampRow(row: number): number {
    if (row < 0) return 0
    if (row >= this.rows) return this.rows - 1
    return row
  }
}