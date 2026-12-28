import { 
    DoctorInstruction, 
    LocalDate, 
    PetRef, 
    Place, 
    StatusBasis, 
    VaccinationPlace, 
    VaccineKind 
} from "../domain/Model"
import { 
    AppError,
    AuthorizationError,
    NotFoundError
} from "./AppError"
import { 
    ActorId,
    ClientPetRegistry, 
    PetVaccinationCard, 
    PetVaccinationCardRepository, 
    ReminderSettingsProvider, 
    ShiftAccessService, 
    VaccineCatalog 
} from "./Ports"

interface ReminderEntry {
    readonly clientName: string
    readonly petName: string
    readonly dueDate: string
    readonly vaccineKind: string
    readonly phone: string
}

class VaccinationApplicationService {
    constructor(
        private readonly cardRepo: PetVaccinationCardRepository,
        private readonly clientPetRegistry: ClientPetRegistry,
        private readonly shiftAccess: ShiftAccessService,
        private readonly vaccineCatalog: VaccineCatalog,
        private readonly setting: ReminderSettingsProvider,
    ) {}

    AddPlan(
        actorId: ActorId,
        plan: {
            petRef: string,
            vaccineKind: string,
            dueDate: string,
            doctorName: string,
            doctorNote: string,
        },
    ): string {
        this.RequireAdmin(actorId)
        
        const petRef = PetRef.Create(plan.petRef)
        this.RequireExistingPet(petRef)

        const vaccineKind = VaccineKind.Create(plan.vaccineKind)
        const dueDate = LocalDate.Create(plan.dueDate)
        const instruction = DoctorInstruction.Create(plan.doctorName, plan.doctorNote)

        const card = this.cardRepo.FindByPetRef(petRef) ?? new PetVaccinationCard(petRef)
        const planId = card.AddPlan(vaccineKind, dueDate, instruction)

        this.cardRepo.Save(card)
        return planId
    }

    RecordVaccination(
        actorId: ActorId,
        record: {
            petRef: string
            vaccineKind: string
            administeredOn: string
            place: Place
            source: string
        }): void {
        this.RequireAdmin(actorId)

        const petRef = PetRef.Create(record.petRef)
        this.RequireExistingPet(petRef)

        const vaccineKind = VaccineKind.Create(record.vaccineKind)
        if (!this.vaccineCatalog.IsKnown(vaccineKind)) {
            throw new AppError(`Вид прививки "${vaccineKind.ToString()}" отсутствует в наборе врача`)
        }

        const administeredOn = LocalDate.Create(record.administeredOn)
        const place = VaccinationPlace.Create(record.place)
        const source = StatusBasis.Create(record.source)

        const card = this.cardRepo.FindByPetRef(petRef) ?? new PetVaccinationCard(petRef)
        card.RecordVaccination(vaccineKind, administeredOn, place, source)
        
        this.cardRepo.Save(card)
    }

    MarkPetStatus(
        actorId: ActorId,
        status: {
            petRef: string
            status: "Missing" | "Deceased"
            basis: string
        }
    ): void {
        this.RequireAdmin(actorId)

        const petRef = PetRef.Create(status.petRef)
        this.RequireExistingPet(petRef)

        const basis = StatusBasis.Create(status.basis)
        const card = this.cardRepo.FindByPetRef(petRef) ?? new PetVaccinationCard(petRef)

        if (status.status === "Missing") {
            card.MarkMissing(basis)
        } else {
            card.MarkDeceased(basis)
        }

        this.cardRepo.Save(card)
    }

    MarkPetFound(
        actorId: ActorId,
        petRefRaw: string
    ): void {
        this.RequireAdmin(actorId)

        const petRef = PetRef.Create(petRefRaw)
        const card = this.cardRepo.FindByPetRef(petRef)
        if (!card) {
            throw new NotFoundError(`Карточка питомца ${petRef.ToString()} не найдена`)
        }

        card.MarkFound()
        this.cardRepo.Save(card)
    }

    GetReminderList(
        actorId: ActorId,
        listDateRaw: string
    ): readonly ReminderEntry[] {
        this.RequireShiftReadAccess(actorId)

        const window = this.setting.GetReminderWindow()
        if (!window) {
            throw new AppError("Окно напоминаний N не задано для смены") // Так не должно быть
        }

        const listDate = LocalDate.Create(listDateRaw)
        const entries: { dueDate: LocalDate, entry: ReminderEntry }[] = []
        for (const card of this.cardRepo.FindAll()) {
            const upcoming = card.GetUpcomingPlans(listDate, window)
            if (upcoming.length === 0) {
                continue
            }

            const contact = this.clientPetRegistry.FindPetContact(card.petRef)
            if (!contact) {
                continue
            }

            for (const plan of upcoming) {
                entries.push({
                    dueDate: plan.currentDueDate,
                    entry: {
                        clientName: contact.clientName,
                        petName: contact.petName,
                        dueDate: plan.currentDueDate.value,
                        vaccineKind: plan.vaccineKind.ToString(),
                        phone: contact.phone,
                    }
                })
            }
        }

        entries.sort((a, b) => a.dueDate.CompareTo(b.dueDate))
        return entries.map((item) => item.entry)
    }

    CorrectPlanDueDate(
        actorId: ActorId,
        plan: {
            petRef: string
            planId: string
            newDueDate: string
            doctorName: string
            doctorNote: string
        },
    ): void {
        this.RequireAdmin(actorId)

        const petRef = PetRef.Create(plan.petRef)
        const card = this.cardRepo.FindByPetRef(petRef)
        if (!card) {
            throw new NotFoundError(`Карточка питомца ${petRef.ToString()} не найдена`)
        }

        const newDueDate = LocalDate.Create(plan.newDueDate)
        const instruction = DoctorInstruction.Create(plan.doctorName, plan.doctorNote)

        card.CorrectPlanDueDate(plan.planId, newDueDate, instruction)
        this.cardRepo.Save(card)
    }

    private RequireAdmin(actorId: ActorId): void {
        if (!this.shiftAccess.HasRole(actorId, "Admin")) {
            throw new AuthorizationError("Операция доступна только администратору на смене")
        }
    }

    private RequireShiftReadAccess(actorId: ActorId): void {
        const canRead = 
            this.shiftAccess.HasRole(actorId, "Admin") ||
            this.shiftAccess.HasRole(actorId, "Caller")
        if (!canRead) {
            throw new AuthorizationError("У сотрудника нет доступа")
        }
    }

    private RequireExistingPet(petRef: PetRef): void {
        if (!this.clientPetRegistry.FindPetContact(petRef)) {
            throw new NotFoundError(`Питомец ${petRef.ToString()} не найден`)
        }
    }
}

export {
    VaccinationApplicationService,
    ReminderEntry,
}