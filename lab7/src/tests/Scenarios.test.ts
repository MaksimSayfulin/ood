import { beforeEach, describe, expect, it } from "vitest"
import { AppError, NotFoundError } from "../app/AppError"
import { VaccinationApplicationService } from "../app/VaccinationApplicationService"
import { DomainError } from "../domain/DomainError"
import { PetRef } from "../domain/Model"
import {
  InMemoryClientPetRegistry,
  InMemoryPetVaccinationCardRepository,
  InMemoryReminderSettingsProvider,
  InMemoryShiftAccessService,
  InMemoryVaccineCatalog,
} from "../infrastructure/Memory"

describe("Сценарии С1–С5 и предметные правила R1–R7", () => {
  const ADMIN = "emp-admin"
  const CALLER = "emp-caller"

  let cardRepo: InMemoryPetVaccinationCardRepository
  let clientPetRegistry: InMemoryClientPetRegistry
  let shiftAccess: InMemoryShiftAccessService
  let vaccineCatalog: InMemoryVaccineCatalog
  let reminderSettings: InMemoryReminderSettingsProvider
  let app: VaccinationApplicationService

  beforeEach(() => {
    cardRepo = new InMemoryPetVaccinationCardRepository()
    clientPetRegistry = new InMemoryClientPetRegistry()
    shiftAccess = new InMemoryShiftAccessService()
    vaccineCatalog = new InMemoryVaccineCatalog()
    reminderSettings = new InMemoryReminderSettingsProvider()

    shiftAccess.AssignRole(ADMIN, "Admin")
    shiftAccess.AssignRole(CALLER, "Caller")
    vaccineCatalog.AddKind("Бета")
    vaccineCatalog.AddKind("Альфа")
    reminderSettings.SetWindow(3)

    clientPetRegistry.RegisterPet({
      petRef: "pet-1",
      clientName: "Клиент-1",
      petName: "Питомец-1",
      phone: "+7-900-111-11-11",
    })
    clientPetRegistry.RegisterPet({
      petRef: "pet-2",
      clientName: "Клиент-1",
      petName: "Питомец-2",
      phone: "+7-900-111-11-11",
    })

    app = new VaccinationApplicationService(
      cardRepo,
      clientPetRegistry,
      shiftAccess,
      vaccineCatalog,
      reminderSettings,
    )
  })

  it("вносит план по указанию врача и отклоняет без указания или для неизвестного питомца", () => {
    const planId = app.AddPlan(ADMIN, {
      petRef: "pet-1",
      vaccineKind: "Бета",
      dueDate: "2026-03-12",
      doctorName: "Иванов",
      doctorNote: "Плановая ревакцинация",
    })

    expect(planId).toBeTruthy()

    expect(() =>
      app.AddPlan(ADMIN, {
        petRef: "pet-1",
        vaccineKind: "Бета",
        dueDate: "2026-03-12",
        doctorName: "",
        doctorNote: "От себя",
      }),
    ).toThrow(DomainError)

    expect(() =>
      app.AddPlan(ADMIN, {
        petRef: "unknown-pet",
        vaccineKind: "Бета",
        dueDate: "2026-03-12",
        doctorName: "Иванов",
        doctorNote: "План",
      }),
    ).toThrow(NotFoundError)

    const card = cardRepo.FindByPetRef(PetRef.Create("pet-1"))
    expect(card?.GetPlans()).toHaveLength(1)
  })

  it("фиксирует внешнюю прививку с датой из справки и отклоняет неизвестный вид", () => {
    app.RecordVaccination(ADMIN, {
      petRef: "pet-1",
      vaccineKind: "Бета",
      administeredOn: "2026-03-05",
      place: "Другая клиника",
      source: "Справка из клиники ВетПлюс",
    })

    const records = cardRepo
      .FindByPetRef(PetRef.Create("pet-1"))!
      .GetRecords()
    expect(records).toHaveLength(1)
    expect(records[0].administeredOn.value).toBe("2026-03-05")
    expect(records[0].place.IsExternal()).toBe(true)

    expect(() =>
      app.RecordVaccination(ADMIN, {
        petRef: "pet-1",
        vaccineKind: "Неизвестная",
        administeredOn: "2026-03-05",
        place: "Наша клиника",
        source: "Журнал",
      }),
    ).toThrow(AppError)
  })

  it("пропавший или умерший питомец не попадает в список, но история сохраняется", () => {
    app.AddPlan(ADMIN, {
      petRef: "pet-2",
      vaccineKind: "Бета",
      dueDate: "2026-03-12",
      doctorName: "Иванов",
      doctorNote: "План",
    })

    app.MarkPetStatus(ADMIN, {
      petRef: "pet-2",
      status: "Missing",
      basis: "Звонок владельца",
    })

    expect(app.GetReminderList(CALLER, "2026-03-10")).toHaveLength(0)
    expect(
      cardRepo.FindByPetRef(PetRef.Create("pet-2"))!.GetPlans(),
    ).toHaveLength(1)

    app.MarkPetFound(ADMIN, "pet-2")
    expect(app.GetReminderList(CALLER, "2026-03-10")).toHaveLength(1)

    app.MarkPetStatus(ADMIN, {
      petRef: "pet-2",
      status: "Deceased",
      basis: "Сообщение владельца",
    })
    expect(app.GetReminderList(CALLER, "2026-03-10")).toHaveLength(0)
    expect(() =>
      app.MarkPetStatus(ADMIN, {
        petRef: "pet-2",
        status: "Missing",
        basis: "Ошибка",
      }),
    ).toThrow(DomainError)
  })

  it("граничные даты окна [D, D+N], сортировка и отказ без заданного N", () => {
    app.AddPlan(ADMIN, {
      petRef: "pet-1",
      vaccineKind: "Бета",
      dueDate: "2026-03-09", 
      doctorName: "Иванов",
      doctorNote: "План 1",
    })
    app.AddPlan(ADMIN, {
      petRef: "pet-1",
      vaccineKind: "Альфа",
      dueDate: "2026-03-13", 
      doctorName: "Иванов",
      doctorNote: "План 2",
    })
    app.AddPlan(ADMIN, {
      petRef: "pet-2",
      vaccineKind: "Бета",
      dueDate: "2026-03-10", 
      doctorName: "Иванов",
      doctorNote: "План 3",
    })
    app.AddPlan(ADMIN, {
      petRef: "pet-2",
      vaccineKind: "Альфа",
      dueDate: "2026-03-14", 
      doctorName: "Иванов",
      doctorNote: "План 4",
    })

    const list = app.GetReminderList(CALLER, "2026-03-10")
    expect(list).toHaveLength(2)
    expect(list[0].dueDate).toBe("2026-03-10")
    expect(list[0].petName).toBe("Питомец-2")
    expect(list[1].dueDate).toBe("2026-03-13")
    expect(list[1].petName).toBe("Питомец-1")
    expect(list[0].phone).toBe(list[1].phone)

    reminderSettings.SetWindow(undefined)
    expect(() => app.GetReminderList(CALLER, "2026-03-10")).toThrow(
      AppError,
    )
  })

  it("исправляет срок плана по указанию врача и сохраняет след исходного внесения", () => {
    const planId = app.AddPlan(ADMIN, {
      petRef: "pet-1",
      vaccineKind: "Бета",
      dueDate: "2026-03-14",
      doctorName: "Иванов",
      doctorNote: "Первичный план",
    })

    expect(app.GetReminderList(CALLER, "2026-03-10")).toHaveLength(0)

    app.CorrectPlanDueDate(ADMIN, {
      petRef: "pet-1",
      planId,
      newDueDate: "2026-03-12",
      doctorName: "Иванов",
      doctorNote: "Опечатка, должно быть 12.03",
    })

    const list = app.GetReminderList(CALLER, "2026-03-10")
    expect(list).toHaveLength(1)
    expect(list[0].dueDate).toBe("2026-03-12")

    const plan = cardRepo
      .FindByPetRef(PetRef.Create("pet-1"))!
      .GetPlans()[0]
    expect(plan.initialDueDate.value).toBe("2026-03-14")
    expect(plan.corrections).toHaveLength(1)
  })
})