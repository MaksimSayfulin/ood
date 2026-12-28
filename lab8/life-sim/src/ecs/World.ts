type EntityID = number

class World<TComponents extends object> {
    private nextID: EntityID = 1
    private alive = new Set<EntityID>()
    private pendingDestroy = new Set<EntityID>()
    private stores = new Map<keyof TComponents, Map<EntityID, unknown>>()
    
    CreateEntity(): EntityID {
        const id = this.nextID++
        this.alive.add(id)
        return id
    }

    DestroyEntity(id: EntityID): void {
        if (this.alive.has(id)) {
            this.pendingDestroy.add(id)
        }
    }

    IsAlive(id: EntityID): boolean {
        return this.alive.has(id) && !this.pendingDestroy.has(id)
    }

    Flush(): void {
        for (const id of this.pendingDestroy) {
            this.alive.delete(id)
            for (const store of this.stores.values()) {
                store.delete(id)
            }
        }
        this.pendingDestroy.clear()
    }

    AddComponent<K extends keyof TComponents>(
        id: EntityID,
        name: K,
        data: TComponents[K],
    ): void {
        if (!this.IsAlive(id)) return
        let store = this.stores.get(name)
        if (!store) {
            store = new Map()
            this.stores.set(name, store)
        }
        store.set(id, data)
    }

    GetComponent<K extends keyof TComponents>(
        id: EntityID,
        name: K
    ): TComponents[K] | undefined {
        if (!this.IsAlive(id)) return undefined
        return this.stores.get(name)?.get(id) as TComponents[K] | undefined
    }

    HasComponent<K extends keyof TComponents>(
        id: EntityID,
        name: K,
    ): boolean {
        return this.IsAlive(id) && (this.stores.get(name)?.has(id) ?? false)
    }

    RemoveComponent<K extends keyof TComponents>(
        id: EntityID,
        name: K,
    ): void {
        this.stores.get(name)?.delete(id)
    }

    Query<K extends keyof TComponents>(...names: K[]): EntityID[] {
        if (names.length === 0) {
            const all: EntityID[] = []
            for (const id of this.alive) {
                if (!this.pendingDestroy.has(id)) all.push(id)
            }
            return all
        }

        let smallest: Map<EntityID, unknown> | undefined
        for (const name of names) {
            const store = this.stores.get(name)
            if (!store || store.size === 0) return []
            if (!smallest || store.size < smallest.size) {
                smallest = store
            }
        }

        const result: EntityID[] = []
        for (const id of smallest!.keys()) {
            if (!this.IsAlive(id)) continue

            let matches = true
            for (const name of names) {
                if (!this.stores.get(name)!.has(id)) {
                   matches = false
                  break
                }
            }
            if (matches) result.push(id)
        }
        return result
    }

    GetEntityCount(): number {
        return this.alive.size - this.pendingDestroy.size
    }

    GetAllComponents(entityId: EntityID): Record<string, unknown> {
        const result: Record<string, unknown> = {}
        if (!this.IsAlive(entityId)) return result

        for (const [name, store] of this.stores.entries()) {
            if (store.has(entityId)) {
                result[name as string] = store.get(entityId)
            }
        }
        return result
    }

    GetComponentNames(): string[] {
        return Array.from(this.stores.keys()) as string[]
    }
}

export {
    World,
}

export type {
    EntityID,
}