import { beforeEach, describe, expect, it } from "vitest"
import { AuthorizationError } from "../app/AppError"
import { VaccinationApplicationService } from "../app/VaccinationApplicationService"
import { PetRef } from "../domain/Model"
import {
  InMemoryClientPetRegistry,
  InMemoryPetVaccinationCardRepository,
  InMemoryReminderSettingsProvider,
  InMemoryShiftAccessService,
  InMemoryVaccineCatalog,
} from "../infrastructure/Memory"

describe("Авторизация при прямом вызове прикладных сценариев", () => {
  const ADMIN = "emp-admin"
  const CALLER = "emp-caller"
  const NO_ROLE = "emp-off-shift"

  let cardRepo: InMemoryPetVaccinationCardRepository
  let shiftAccess: InMemoryShiftAccessService
  let app: VaccinationApplicationService

  beforeEach(() => {
    cardRepo = new InMemoryPetVaccinationCardRepository()
    const clientPetRegistry = new InMemoryClientPetRegistry()
    shiftAccess = new InMemoryShiftAccessService()
    const vaccineCatalog = new InMemoryVaccineCatalog()
    const reminderSettings = new InMemoryReminderSettingsProvider()

    shiftAccess.AssignRole(ADMIN, "Admin")
    shiftAccess.AssignRole(CALLER, "Caller")
    vaccineCatalog.AddKind("Бета")
    reminderSettings.SetWindow(3)

    clientPetRegistry.RegisterPet({
      petRef: "pet-1",
      clientName: "Клиент-1",
      petName: "Питомец-1",
      phone: "+7-900-111-11-11",
    })

    app = new VaccinationApplicationService(
      cardRepo,
      clientPetRegistry,
      shiftAccess,
      vaccineCatalog,
      reminderSettings,
    )

    app.AddPlan(ADMIN, {
      petRef: "pet-1",
      vaccineKind: "Бета",
      dueDate: "2026-03-12",
      doctorName: "Иванов",
      doctorNote: "План",
    })
  }) 

  it("Обзвонщик может читать список, но не может вносить изменения (состояние не меняется)", () => {
    expect(app.GetReminderList(CALLER, "2026-03-10")).toHaveLength(1)

    expect(() =>
      app.AddPlan(CALLER, {
        petRef: "pet-1",
        vaccineKind: "Бета",
        dueDate: "2026-03-11",
        doctorName: "Иванов",
        doctorNote: "Попытка обзвонщика",
      }),
    ).toThrow(AuthorizationError)

    expect(() =>
      app.MarkPetStatus(CALLER, {
        petRef: "pet-1",
        status: "Missing",
        basis: "Попытка обзвонщика",
      }),
    ).toThrow(AuthorizationError)

    const card = cardRepo.FindByPetRef(PetRef.Create("pet-1"))!
    expect(card.GetPlans()).toHaveLength(1)
    expect(card.GetStatus().status).toBe("Active")
  })

  it("Сотрудник без роли на смене получает отказ на чтение и запись", () => {
    expect(() => app.GetReminderList(NO_ROLE, "2026-03-10")).toThrow(
      AuthorizationError,
    )
    expect(() =>
      app.RecordVaccination(NO_ROLE, {
        petRef: "pet-1",
        vaccineKind: "Бета",
        administeredOn: "2026-03-09",
        place: "Наша клиника",
        source: "Журнал",
      }),
    ).toThrow(AuthorizationError)
  })

  it("После отзыва роли на смене последующие обращения сразу отклоняются", () => {
    expect(app.GetReminderList(CALLER, "2026-03-10")).toHaveLength(1)

    shiftAccess.RevokeRole(CALLER, "Caller")

    expect(() => app.GetReminderList(CALLER, "2026-03-10")).toThrow(
      AuthorizationError,
    )
  })
})