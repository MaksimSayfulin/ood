import { DomainError } from "./DomainError"
import { 
    DoctorInstruction,
    LocalDate,
    PetRef, 
    PetStatus, 
    ReminderWindow, 
    StatusBasis, 
    VaccinationPlace, 
    VaccineKind 
} from "./Model"

interface PlanCorrection {
    readonly previousDueDate: LocalDate
    readonly newDueDate: LocalDate
    readonly instruction: DoctorInstruction
}

interface VaccinationPlanSnapshot { // Можно отказаться
  readonly id: string
  readonly vaccineKind: VaccineKind
  readonly currentDueDate: LocalDate
  readonly initialDueDate: LocalDate
  readonly initialInstruction: DoctorInstruction
  readonly corrections: readonly PlanCorrection[]
}

class VaccinationPlan {
    private readonly corrections:PlanCorrection[] = []

    constructor(
        public readonly id: string,
        public readonly vaccineKind: VaccineKind,
        public readonly initialDueDate: LocalDate,
        public readonly initialInstruction: DoctorInstruction,
    ) {}

    get CurrentDueDate(): LocalDate {
        if (this.corrections.length === 0) {
            return this.initialDueDate
        }
        return this.corrections[this.corrections.length -1].newDueDate
    }

    CorrectDueDate(newDueDate: LocalDate, instruction: DoctorInstruction) {
        if (this.CurrentDueDate.Equals(newDueDate)) {
            throw new DomainError("Новый срок совпадает с текущим сроком плана")
        }
        this.corrections.push({
            previousDueDate: this.CurrentDueDate,
            newDueDate: newDueDate,
            instruction: instruction,
        })
    }

    ToSnapshot(): VaccinationPlanSnapshot {
        return {
            id: this.id,
            vaccineKind: this.vaccineKind,
            currentDueDate: this.CurrentDueDate,
            initialDueDate: this.initialDueDate,
            initialInstruction: this.initialInstruction,
            corrections: [...this.corrections],
        }
    }
}

interface VaccinationRecord {
    readonly vaccineKind: VaccineKind
    readonly administeredOn: LocalDate
    readonly place: VaccinationPlace
    readonly source: StatusBasis
}

interface StatusChangeEntry {
    readonly status: PetStatus
    readonly basis?: StatusBasis
}

class PetVaccinationCard {
    private status: PetStatus = PetStatus.Create("Active")
    private readonly statusHistory: StatusChangeEntry[] = [
        {status: this.status},
    ]
    private readonly plans: VaccinationPlan[] = []
    private readonly records: VaccinationRecord[] = []
    private nextPlanSeq = 1

    constructor(public readonly petRef: PetRef) {}

    AddPlan(
        vaccineKind: VaccineKind,
        dueDate: LocalDate,
        instruction: DoctorInstruction,
    ): string {
        const planId = `${this.petRef.ToString()}-plan-${this.nextPlanSeq++}`
        const plan = new VaccinationPlan(planId, vaccineKind, dueDate, instruction)
        this.plans.push(plan)
        return planId
    }

    CorrectPlanDueDate(
        planId: string,
        newDueDate: LocalDate,
        instruction: DoctorInstruction,
    ): void {
        const plan = this.plans.find((p) => p.id === planId)
        if (!plan) {
            throw new DomainError(`План с идентификатором ${planId} не найден`)
        }
        plan.CorrectDueDate(newDueDate, instruction)
    }

    RecordVaccination(
        vaccineKind: VaccineKind,
        administeredOn: LocalDate,
        place: VaccinationPlace,
        source: StatusBasis
    ): void {
        this.records.push({
            vaccineKind,
            administeredOn,
            place,
            source
        })
    }

    MarkMissing(basis: StatusBasis): void {
        if (this.status.status === "Deceased" || this.status.status === "Missing") {
            throw new DomainError("Нельзя отметить пропавшим питомца со статусом Deceased или Missing")
        }
        this.status = PetStatus.Create("Missing")
        this.statusHistory.push({status: this.status, basis})
    }

    MarkDeceased(basis: StatusBasis): void {
        if (this.status.status === "Deceased" || this.status.status === "Missing") {
            throw new DomainError("Нельзя отметить умершим питомца со статусом Deceased или Missing")
        }
        this.status = PetStatus.Create("Deceased")
        this.statusHistory.push({status: this.status, basis})
    }

    MarkFound(): void {
        if (this.status.status !== "Missing") {
            throw new DomainError("Снять отметку пропажи можно только со статуса Missing")
        }
        this.status = PetStatus.Create("Active")
        this.statusHistory.push({status: this.status})
    }

    GetUpcomingPlans(listDate: LocalDate, window: ReminderWindow): readonly VaccinationPlanSnapshot[] {
        if (this.status.IsExludeFromReminders()) {
            return []
        }

        const upperBound = listDate.AddDays(window.ToNumber())
        return this.plans
            .filter((plan) => plan.CurrentDueDate.IsWithin(listDate, upperBound))
            .map((plan) => plan.ToSnapshot())
    }

    GetStatus(): PetStatus {
        return this.status
    }

    GetPlans(): VaccinationPlanSnapshot[] {
        return this.plans.map((p) => p.ToSnapshot())
    }

    GetRecords(): readonly VaccinationRecord[] {
        return [...this.records]
    }

    GetHistoryStatus(): readonly StatusChangeEntry[] {
        return [...this.statusHistory]
    }
}

export {
    PlanCorrection,
    VaccinationPlanSnapshot,
    VaccinationRecord,
    StatusChangeEntry,
    PetVaccinationCard,
}