import {
  ActorId,
  ClientPetRegistry,
  PetContactInfo,
  PetVaccinationCardRepository,
  ReminderSettingsProvider,
  ShiftAccessService,
  ShiftRole,
  VaccineCatalog,
} from "../app/Ports"
import { PetVaccinationCard } from "../domain/PetVaccinationCard"
import { PetRef, ReminderWindow, VaccineKind } from "../domain/Model"

class InMemoryPetVaccinationCardRepository implements PetVaccinationCardRepository
{
  private readonly store = new Map<string, PetVaccinationCard>()

  FindByPetRef(petRef: PetRef): PetVaccinationCard | undefined {
    return this.store.get(petRef.ToString())
  }

  FindAll(): readonly PetVaccinationCard[] {
    return Array.from(this.store.values())
  }

  Save(card: PetVaccinationCard): void {
    this.store.set(card.petRef.ToString(), card)
  }
}

class InMemoryClientPetRegistry implements ClientPetRegistry {
  private readonly contacts = new Map<string, PetContactInfo>()

  RegisterPet(
    info: {
    petRef: string
    clientName: string
    petName: string
    phone: string
  }): void {
    const ref = PetRef.Create(info.petRef)
    this.contacts.set(ref.ToString(), {
      petRef: ref,
      clientName: info.clientName,
      petName: info.petName,
      phone: info.phone,
    })
  }

  FindPetContact(petRef: PetRef): PetContactInfo | undefined {
    return this.contacts.get(petRef.ToString())
  }
}

class InMemoryShiftAccessService implements ShiftAccessService {
  private readonly roles = new Map<ActorId, Set<ShiftRole>>()

  AssignRole(actorId: ActorId, role: ShiftRole): void {
    const current = this.roles.get(actorId) ?? new Set<ShiftRole>()
    current.add(role)
    this.roles.set(actorId, current)
  }

  RevokeRole(actorId: ActorId, role: ShiftRole): void {
    this.roles.get(actorId)?.delete(role)
  }

  HasRole(actorId: ActorId, role: ShiftRole): boolean {
    return this.roles.get(actorId)?.has(role) ?? false
  }
}

class InMemoryVaccineCatalog implements VaccineCatalog {
  private readonly kinds = new Set<string>()

  AddKind(raw: string): void {
    this.kinds.add(VaccineKind.Create(raw).ToString())
  }

  IsKnown(kind: VaccineKind): boolean {
    return this.kinds.has(kind.ToString())
  }
}

class InMemoryReminderSettingsProvider implements ReminderSettingsProvider
{
  private window: ReminderWindow | undefined

  SetWindow(days: number | undefined): void {
    this.window = days === undefined ? undefined : ReminderWindow.Create(days)
  }

  GetReminderWindow(): ReminderWindow | undefined {
    return this.window
  }
}

export {
    InMemoryClientPetRegistry,
    InMemoryPetVaccinationCardRepository,
    InMemoryReminderSettingsProvider,
    InMemoryShiftAccessService,
    InMemoryVaccineCatalog,
}