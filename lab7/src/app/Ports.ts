import { PetVaccinationCard } from "../domain/PetVaccinationCard"
import { PetRef, ReminderWindow, VaccineKind } from "../domain/Model"

type ActorId = string
type ShiftRole = "Admin" | "Caller"

interface PetVaccinationCardRepository {
    FindByPetRef(petRef: PetRef): PetVaccinationCard | undefined
    FindAll():readonly PetVaccinationCard[]
    Save(card: PetVaccinationCard): void
}

interface PetContactInfo {
    readonly petRef: PetRef
    readonly clientName: string
    readonly petName: string
    readonly phone: string
}

interface ClientPetRegistry {
    FindPetContact(petRef: PetRef): PetContactInfo | undefined
}

interface ShiftAccessService {
    HasRole(actor: ActorId, role: ShiftRole): boolean
}

interface VaccineCatalog {
    IsKnown(kind: VaccineKind): boolean
}

interface ReminderSettingsProvider {
    GetReminderWindow(): ReminderWindow | undefined
}

export {
    PetVaccinationCard,
    PetContactInfo,
    PetVaccinationCardRepository,
    ClientPetRegistry,
    ShiftAccessService,
    VaccineCatalog,
    ReminderSettingsProvider,
    ActorId,
    ShiftRole,
}