class Rng {
  private state: number

  constructor(seed: number) {
    this.state = seed >>> 0
  }

  Next(): number {
    this.state = (this.state + 0x6d2b79f5) >>> 0
    let t = Math.imul(this.state ^ (this.state >>> 15), 1 | this.state)
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296
  }

  Range(min: number, max: number): number {
    return min + this.Next() * (max - min)
  }

  Chance(probability: number): boolean {
    if (probability <= 0) return false
    if (probability >= 1) return true
    return this.Next() < probability
  }
}

export {
    Rng,
}