export const SIM_CONFIG = {
    worldWidth: 100,
    worldHeight: 100,
    cellSize: 10,
    fixedDt: 0.05,

    mutationProbability: 0.08,
    mutatedMovement: {
        speed: 3.5,
        energyCostPerMeter: 0.4
    },

    plant: {
        maxEnergy: 100,
        initialEnergy: 60,
        photosynthesisRate: 12,
        metabolismRate: 1,
        reproduction: {
            energyThresholdRation: 0.8,
            cooldown: 6,
            offspringCount: 2,
            spawnRadius: 6,
            minSpacing: 3.5,
        },
        radius: 0.9,
    },

    herbivore: {
        maxEnergy: 150,
        initialEnergy: 100,
        speed: 6,
        energyCostPerMeter: 0.6,
        metabolismRate: 2.5,
        diet: {
            detectRadius: 14,
            eatRadius: 2.2,
            eatRate: 30,
        },
        flee: {
            detectRadius: 12,
            fleeSpeed: 9,
        },
        reproduction: {
            energyThresholdRatio: 0.75,
            cooldown: 8,
            offspringCount: 1,
            spawnRadius: 3,
            energyTransferRatio: 0.4,
        },
        radius: 1.1,
    },

    predator: {
        maxEnergy: 200,
        initialEnergy: 130, 
        speed: 12.5,
        energyCostPerMeter: 0.8,
        metabolismRate: 3.5,
        diet: {
            detectRadius: 18,
            eatRadius: 2.5,
            eatRate: 45,
        },
        reproduction: {
            energyThresholdRatio: 0.75,
            cooldown: 10,
            offspringCount: 1,
            spawnRadius: 3,
            energyTransferRatio: 0.45,
        },
        radius: 1.3
    },
} as const