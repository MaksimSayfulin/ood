import { DomainError } from "./DomainError"

class LocalDate {
    private constructor(public readonly value: string) {}

    static Create(date: string): LocalDate {
        if (!/^\d{4}-\d{2}-\d{2}$/.test(date)) {
            throw new DomainError("Некорретный формат даты")
        }

        const [year, month, day] = date.split('-').map(Number)
        const check = new Date(Date.UTC(year, month - 1, day))
        if (
            check.getUTCFullYear() !== year ||
            check.getUTCMonth() !== month - 1 ||
            check.getUTCDate() !== day
        ) {
            throw new DomainError("Несуществующая дата")
        }

        return new LocalDate(date)
    }

    AddDays(days: number): LocalDate {
        const [year, month, day] = this.value.split('-').map(Number)
        const next = new Date(Date.UTC(year, month - 1, day + days))
        return new LocalDate(next.toISOString().slice(0, 10))
    }

    Equals(other: LocalDate): boolean {
        return this.value === other.value
    }

    CompareTo(other: LocalDate): number {
        return this.value.localeCompare(other.value)
    }

    IsWithin(start: LocalDate, end: LocalDate): boolean {
        return this.CompareTo(start) >= 0 && this.CompareTo(end) <= 0
    }
}

class PetRef {
    private constructor(public readonly value: string) {}

    static Create(raw: string): PetRef {
        const normalized = raw.trim()
        if (normalized.length === 0) {
            throw new DomainError("Идентификатор не может быть пустым")
        }
        return new PetRef(normalized)
    }

    Equals(other: PetRef): boolean {
        return this.value === other.value
    }

    ToString(): string {
        return this.value
    }
}

class VaccineKind {
    private constructor(public readonly value: string) {}

    static Create(vaccine: string): VaccineKind {
        const normalized = vaccine.trim()
        if (normalized.length === 0) {
            throw new DomainError("Вакцина не должна быть пустой")
        }
        return new VaccineKind(normalized)
    }

    Equals(other: VaccineKind): boolean {
        return this.value === other.value
    }

    ToString(): string {
        return this.value
    }
}

class ReminderWindow {
    private constructor(public readonly value: number) {}

    static Create(days: number): ReminderWindow {
        if (!Number.isInteger(days) || days < 0) {
            throw new DomainError("Временное окно напоминания не может быть пустым")
        }
        return new ReminderWindow(days)
    }

    Equals(other: ReminderWindow): boolean {
        return this.value === other.value
    }

    ToNumber(): number {
        return this.value
    }
}

class DoctorInstruction {
    private constructor(
        public readonly doctorName: string,
        public readonly note: string,
    ) {}

    static Create(doctorName: string, note: string): DoctorInstruction {
        const cleanDoctorName = doctorName.trim()
        const cleanNote = note.trim()

        if (cleanDoctorName === "") {
            throw new DomainError("Не указано имя врача")
        }
        if (cleanNote === "") {
            throw new DomainError("Не указано содержание указания врача")
        }
        
        return new DoctorInstruction(cleanDoctorName, cleanNote)
    }

    Equals(other: DoctorInstruction): boolean {
        return this.doctorName === other.doctorName && this.note === other.note
    }
}

class StatusBasis {
    private constructor(public readonly source: string) {}

    static Create(source: string): StatusBasis {
        const normalizedSource = source.trim()
        if (normalizedSource.length === 0) {
            throw new DomainError("Ну указано обоснования состояние")
        }
        return new StatusBasis(normalizedSource)
    }

    Equals(other: StatusBasis): boolean {
        return this.source === other.source
    }
}

type Place = "Наша клиника" | "Другая клиника"
class VaccinationPlace {
    private constructor(public readonly place: Place) {}

    static Create(place: Place): VaccinationPlace {
        return new VaccinationPlace(place)
    }

    IsExternal(): boolean {
        return this.place !== "Наша клиника"
    }

    Equals(other: VaccinationPlace): boolean {
        return this.place === other.place
    }
}

type PetStatusType = "Active" | "Missing" | "Deceased"
class PetStatus {
    private constructor(public readonly status: PetStatusType) {}

    static Create(status: PetStatusType): PetStatus {
        return new PetStatus(status)
    }

    IsExludeFromReminders(): boolean {
        return this.status !== "Active"
    }
}

export {
    LocalDate,
    PetRef,
    VaccineKind,
    ReminderWindow,
    DoctorInstruction,
    StatusBasis,
    VaccinationPlace,
    PetStatus,
    Place,
}