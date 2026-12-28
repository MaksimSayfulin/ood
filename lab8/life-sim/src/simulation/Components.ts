import { World } from "../ecs/World"

type FoodType = 'plant' | 'animal'
type ReproductionMode = 'division' | 'birth'
type BaseShape = 'triangle' | 'square'

interface Position {
    x: number
    y: number
}

interface Velocity {
    vx: number
    vy: number
}

interface Energy {
    current: number
    max: number
}

interface Movement {
    speed: number
    energyCostPerMeter: number
    wanderAngle: number
    wanderTimer: number
}

interface Metabolism {
    rate: number
}

interface Photosynthesis {
    rate: number
}

interface FoodSource {
    type: FoodType
}

interface Diet {
    eatsPlant: boolean
    eatsAnimal: boolean
    detectRadius: number
    eatRadius: number
    eatRate: number
}

interface Flee {
    detectRadius:number
    fleeSpeed: number
}

interface Reproduction {
    mode: ReproductionMode
    energyTresholdRatio: number
    cooldown: number
    timeSinceLast: number
    offspringCount: number
    spawnRadius: number
    energyTransferRatio: number
    minSpacing?: number
}

interface Renderable {
    shape: BaseShape
    radius: number
}

interface ComponentMap {
    position: Position
    velocity: Velocity
    energy: Energy
    movement: Movement
    metabolism: Metabolism
    photosynthesis: Photosynthesis
    foodSource: FoodSource
    diet: Diet
    flee: Flee
    reproduction: Reproduction
    renderable: Renderable
}

type SimWorld = World<ComponentMap>

export type {
    SimWorld, 
    FoodType,
    ReproductionMode,
    BaseShape,
    Position,
    Velocity,
    Energy,
    Movement,
    Metabolism,
    Photosynthesis,
    FoodSource,
    Diet,
    Flee,
    Reproduction,
    Renderable,
    ComponentMap,
}