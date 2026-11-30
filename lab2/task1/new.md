# C3 — анализ влияния нового требования

**Задание 3.** Архитектурный анализ (реализация **не** выполняется) на базе
C3-диаграммы из задания 2. Рабочая копия диаграммы приложена с пометками.

**Новое требование (предмет анализа).** Пользователь может **выделять и
удалять отдельные фигуры внутри вложенных групп**, в том числе **несколько
фигур на разных уровнях вложенности**. Если после удаления в группе остаётся
**менее двух фигур**, такая группа **автоматически распадается**. Удаление —
**обратимая операция**: `Undo` восстанавливает удалённые фигуры **и исходную
структуру групп**, `Redo` повторяет удаление.

---

## 0. Термины

- **as-is** — то, что уже так реализовано в коде **сейчас** (подтверждено
  чтением исходников и целевыми пробами, см. §7). Не путать с желаемым.
- **to-be** — **предполагаемые** изменения, которые нужно сделать/проверить;
  **не реализованы**. Помечены на копии диаграммы жёлтым.
- **уже реализовано as-is** — помечено зелёным; **почти без изменений** —
  обычным.

---

## 1. Краткий вывод (headline)

1. **Описанная функциональность в текущей реализации уже по существу
   реализована.** `editor::DeleteShapesCommand`
   ([`Editor/Commands/Commands.cpp`](Editor/Commands/Commands.cpp)) уже:
   - рекурсивно удаляет выбранные id на **любом уровне вложенности**
     (`DeleteFromTopLevel` + `DeleteFromGroup`, проверка `ids.contains(...)` на
     каждом уровне);
   - поддерживает **несколько фигур на разных уровнях** одновременно
     (`m_selectedIds` → `std::unordered_set<std::string> ids`);
   - **авто-распадает группы с <2 фигурами** (`GetChildCount()==0` **или**
     `==1`, т.е. «менее двух»), продвигая единственного оставшегося ребёнка
     (`m_collapsed`, `CollapsedGroup`), в т.ч. **каскадно**;
   - **обратимо**: `Execute` ↔ `Unexecute`, `Undo` восстанавливает фигуры и
     структуру групп (`m_removed` + `m_collapsed`, восстановление в обратном
     порядке), `Redo` повторяет удаление;
   - **одно действие = одна команда** через `editor::UndoHistory`.
   Выделение вложенных фигур тоже уже поддерживается (см. §4.0).
2. **Поэтому, как и предусмотрено заданием**, раздел §8 содержит анализ
   **добавления слоёв** (создание слоёв, видимость, обратимое перемещение
   фигур между слоями). Основной запрос про вложенное удаление анализируется
   параллельно (§3–§7) и отдельно честно обозначено, что он **не является
   новым**, а **что именно остаётся ужесточить/проверить (to-be)**.
3. **Главная польза анализа:** перечислить **риски/вопросы**, которые надо
   закрыть до реализации/жёсткого гарантирования (§6), и **точно разделить
   as-is и to-be** (§7).

---

## 2. Новая диаграмма C3 (копия с пометками изменений)

- **Редактируемый источник (Graphviz DOT):**
  [`diagram/change-impact.dot`](diagram/change-impact.dot)
- **Экспортированное изображение SVG:**
  [`diagram/change-impact.svg`](diagram/change-impact.svg)
- **Экспортированное изображение PNG:**
  [`diagram/change-impact.png`](diagram/change-impact.png)
- **Базовая (без пометок) C3:** [`diagram/editor-architecture.dot`](diagram/editor-architecture.dot),
  [`diagram/editor-architecture.svg`](diagram/editor-architecture.svg).

Перерендер:
```sh
cd diagram
dot -Tsvg change-impact.dot -o change-impact.svg
dot -Tpng change-impact.dot -o change-impact.png
```

Обозначения пометок: **зелёный** = уже реализовано as-is; **жёлтый** =
затронут/нужно изучить + предполагаемое ужесточение to-be; **обычный** = почти
без изменений. Блок-примечание суммирует as-is/to-be. **Нереализованное не
изображается как существующее.**

![C3 as-is + to-be: удаление вложенных фигур](diagram/change-impact.svg)

---

## 3. Таблица затронутых компонентов

Компоненты — из C3 задания 2. «Изучить» = нужно прочитать/проверить контракты;
«изменить (to-be)» = предполагаемая правка, **не** реализована. Снимок as-is
см. §7 и [`editor-architecture.md`](editor-architecture.md).

| Компонент (C3) | Изучить | Изменить (to-be) | Причина | Код |
|---|---|---|---|---|
| **EditorController** | ✔ | ужесточить | Точка входа `UiCommand::DeleteShape`→`DeleteSelected()`. Передаёт всю `m_selectedIds` в `DeleteShapesCommand`. Сейчас `m_selectedIds.clear()` после удаления. Нет **нормализации выбора** (предок+потомок), явного восстановления выбора на продвинутых детях. `CancelGesture()`. `PruneInvalidSelection()` после `Undo/Redo`. Сброс `m_foreignBoundsDirty`. | `Editor/Controller/EditorController.{h,cpp}`: `OnCommand`, `DeleteSelected`, `PruneInvalidSelection`, `Undo/Redo`, `CanUndo/CanRedo`, `m_selectedIds`, `m_foreignBoundsDirty`, `ForeignBounds`, `CancelGesture` |
| **Commands / Undo-Redo** (`ICommand`, **`DeleteShapesCommand`**, `UndoHistory`, `ShapeState`) | ✔ | ужесточить | Ядро требования. `DeleteShapesCommand::Execute/Unexecute`, `DeleteFromTopLevel/DeleteFromGroup`, `m_removed`+`m_collapsed`, `InsertIntoParent/TakeFromParent`, обратный порядок, авто-распад `<2`, `m_executed`. `UndoHistory::Execute` (**не** вызывает `Execute`!), `Undo/Redo/Clear`. Нужно **доказать порядок** при каскаде + одновременных многоуровневых удалениях; поведение **предок+потомок**; стабильность `m_removed`/`m_collapsed` между `Execute`/`Unexecute`. | `Editor/Commands/ICommand.h`, `Commands.h/.cpp`, `UndoHistory.{h,cpp}` |
| **Document** (`shapes::Picture`) | ✔ | ужесточить | `TakeShape` (**только top-level**), `InsertShape`, `FindShapeById`, `FindParentGroup`, `FindTopLevelOwner`, `FindDeepestShapeAt`, `FindShapeAt`, `GetShapes`, `GetShapeIndex`, `ContainsShape`, `OnShapeRemoved/OnOrderChanged`, `MoveShapeToIndex`. Инвариант «группа ≥2» сейчас **только** в `DeleteShapesCommand`, не в `Picture`. `m_shapeSubscriptions`. | `Picture/model/Picture.{h,cpp}` |
| **Shape model** (`IShape`,`Shape`,**`GroupShape`**,`IShapeGeometry`,`ShapeFactory`,`IShapeVisitor`) | ✔ | ужесточить | `GroupShape::TakeChild`,`InsertChild`,`TakeChildren`,`GetChildCount`,`AddChild`,`FindChild`,`AsGroup`,`MoveChildToIndex`; `GroupShape::GetBounds/SetBounds/Move/SetColor/RotateAround/HasRotation`, `Clone` (глубокое); `IShape::AsGroup`,`Accept`,`SetGeometry`. `GroupShape` **сам** не сворачивает себя при `TakeChild`. `GroupShape::SetColor`/`Move`/`SetBounds`/`RotateAround` работают с текущим числом детей. | `Shape/model/GroupShape/*`, `Shape/model/IShape/*`, `Shape/model/Shape/*`, `Shape/model/ShapeGeometry/*`, `Shape/model/ShapeFactory.*` |
| **Input** (`EditorWindow`) | ✔ | почти без изменений | Уже эмитит `UiCommand::DeleteShape`, `OnListRowPressed(row, toggle)`, `OnListRowMoved/Released`, `OnListScrolled`, `OnCancel`, `HasSelectionModifier`, hit-test `layout::*` + `SelectionFrame::HitTest*`. `Delete`/`Backspace`. `m_listDraggedId`. Для вложенного выделения **не** требует правок. (Прямой `controller.Undo/Redo`, см. `editor-architecture.md §6.1`.) | `Editor/Input/EditorWindow.{h,cpp}` |
| **EditorGeometry** (`SelectionFrame`,`SnapEngine`,`GuideLine`,`ResizeHandle`) | ✔ | проверить | `SelectionFrame::HitTest*`,`ApplyHandle`,`GetHandleCenters` для вложенных bounds; `SnapEngine::Find`. Контроллер `ForeignBounds()` берёт **только top-level** `m_document.GetShapes()`, пропуская selected, и кэширует (`m_foreignBoundsDirty`). Авто-распад меняет дерево → snap/hit-test кэш. | `Editor/Geometry/SelectionFrame.*`, `SnapEngine.*` |
| **EditorLayout** | ✔ | почти без изменений | Список слоёв `ShapeListRowsBounds`,`ShapeListRowBounds`,`ShapeListRowHeight`,`HitTestShapeList`. `AppendShapeListRows` (в контроллере) строит вложенные строки (`depth`,`parentId`,`group`, обратный порядок). Авто-распад меняет число строк/скролл. | `Editor/View/EditorLayout.*`, `EditorController::GetShapeListRows/AppendShapeListRows`, `EditorController::OnListRow*` |
| **View** (`EditorView`) | ✔ | почти без изменений | `DrawCanvas`→`Picture::DrawPicture`, `DrawSelectionFrame` по `GetSelectedIds`+`GetShapeBounds`, `DrawShapeList` (вложенные, иконки, группы, скролл), `DrawGuides`, `DrawStatusBar`. Только чтение. После авто-распада перечитывает документ; ручная инвалидация снаружи. | `Editor/View/EditorView.*` |
| **Persistence** (`DocumentSerializer`,`DocumentError`) | ✔ | проверить | `ShapeSavingVisitor`, `groupedVersion=2`, `fileVersion=3`, `group...end`, `ParseShape`, `ShapeFactory::IsSupported`. Авто-распада **перед** сохранением нет специальной обработки; `LoadDocument`→`Picture::ReplaceWith` + `m_history.Clear()`. Группы с <2 в файле **не** запрещены парсером. | `Picture/model/DocumentSerializer.*` |
| **Rendering** (`gfx::ICanvas`,`CanvasSvg`,`NullCanvas`,`SfmlCanvas`,`Color`,`Rect`,`ToSfmlColor`) | ✔ | почти без изменений | `IShape::Draw`→`ShapeDrawingVisitor` рекурсия по `GroupShape::GetChildren`, `PushRotation/PopRotation`. Не участвует в удалении/undo. | `Graphics/*`, `Picture/view/SfmlCanvas.*`, `Picture/view/SfmlColor.*` |
| **EditorLayout/Input hit-test дублирование** | ✔ | проверить | `SelectionFrame::HitTest*` используется и контроллером, и `EditorWindow`, и `EditorView`; `layout::*` и `EditorWindow`. (`editor-architecture.md §6.1`.) | — |
| **App / FilePrompt** | ✔ | почти без изменений | `EditorSession::ConnectSignals`, `EditorApp`. `FilePrompt` для файлов. Не связано с удалением фигур. | `Editor/App/*`, `Editor/File/*` |

---

## 4. Пользовательский сценарий

### 4.0 as-is: как сейчас можно выделить вложенную фигуру (и несколько уровней)

`m_selectedIds` может содержать **id верхнего уровня и id вложенных детей**
(имена глобально уникальны — `Picture::AddShape` проверяет уникальность;
`DocumentSerializer` тоже). 

- **Холст.** `EditorWindow::MouseButtonPressed(Left)` → hit-test панели/списка →
  `m_pointerPressedEvent(canvasPoint, HasSelectionModifier())` →
  `EditorController::OnPointerPressed(point, toggle)`. `m_document.FindShapeAt`
  (top-level) + `m_document.FindDeepestShapeAt` (рекурсивно `GroupShape`);
  `FindTopLevelOwner`, `FindParentGroup`. Повторный клик в уже выделенную
  группу + `pendingChildId` → `SelectOnly(deepestId)`; **toggle**
  (`Ctrl`/`Shift`) → `targetId = selectionInTopLevel ? deepestId : topLevelId`,
  `RemoveFromSelection(topLevelId)`, `ToggleSelection(targetId)`. Можно
  набрать выбор «C (depth-2) + A (depth-1) + Z (top)». `PruneInvalidSelection`.
- **Список «Слои».** `AppendShapeListRows` рекурсивно; `OnListRowPressed(row,
  toggle)`; `OnListRowMoved` (drag, `LocateShape`, `ReorderShapesCommand`).
- **`GetSelectionBounds`** = `GroupBounds` по всем выбранным (вкл. вложенные);
  `SelectionFrame` для каждого + общий. 

### 4.1 Полный сценарий удаления (as-is фактический + to-be)

**Действие в интерфейсе.** Пользователь выделяет одну/несколько фигур внутри
вложенных групп (холст toggle / список / рамка) → нажимает **«Удалить»** /
`Delete` / `Backspace` (`editor::UiCommand::DeleteShape`).

**as-is фактический поток (см. `editor-architecture.md §4`, §5):**

1. `EditorWindow::HandleKey` / toolbar → `m_commandEvent(UiCommand::DeleteShape)`
   → `EditorSession::ConnectSignals` (не `New/OpenDocument`) →
   `EditorController::OnCommand`. 
2. `EditorController::DeleteSelected()`: `if (m_selectedIds.empty()) return;`
   копирует `ids = m_selectedIds`; `CancelGesture()`; создаёт
   `std::make_unique<editor::DeleteShapesCommand>(m_document, ids)`. 
3. `command->Execute()`. Порядок в `DeleteShapesCommand::Execute`: `m_removed/
   m_collapsed.clear()`; `ids`→`unordered_set`; **`DeleteFromTopLevel`**:
   - если `ids.contains(topId)`: `m_document.TakeShape(topId)` → `m_removed
     {parent=nullopt, index, shape}` (весь поддерево; внутри не ищем);
   - иначе `DeleteFromGroup(*group, ids)` рекурсивно; `ids.contains(childId)`
     на каждом уровне; `group->TakeChild`; `m_removed{parentGroupId,index,
     shape}`;
   - **авто-распад** после изменений в `nested`/`group`:
     `GetChildCount()==0` → `m_collapsed{parent,index,group,nullopt}`;
     `GetChildCount()==1` → вынуть единственного, `InsertChild(i,onlyChild)` /
     `Picture::InsertShape`, `m_collapsed{parent,index,group,onlyChildId}`;
     **каскадно** по уровням.
4. **Запись обратимой операции.** `m_history.Execute(std::move(command))`
   (`UndoHistory::Execute`): `m_redo.clear()` + `m_undo.push_back`. **Не
   вызывает `command->Execute()`** — вызов `Execute()` уже был в шаге 3
   (команда применяется, затем регистрируется). `m_executed=true`.
5. **`m_selectedIds.clear(); m_foreignBoundsDirty=true;`.** (as-is: выбор
   очищается, не восстанавливается.)
6. **Изменение документа.**
   - **top-level:** `m_document.TakeShape` → `Picture::m_shapeRemovedEvent`
     (`OnShapeRemoved`), `UnsubscribeFromShape`, `m_shapes.erase`;
   - **nested:** `GroupShape::TakeChild` → только `m_children.erase`, **без**
     `Picture`-сигналов (нет `OnShapeRemoved`); `Picture::m_shapeSubscriptions`
     ключуется по **top-level** id;
   - **продвигаемый ребёнок / авто-распад:** `Picture::InsertShape` (top-level,
     `OnShapeAdded`) или `GroupShape::InsertChild` (nested, **без** сигнала);
   - `OnOrderChanged` эмитится `Picture::MoveShapeToIndex`, **не**
     `DeleteShapesCommand`; **`Picture::OnShapeRemoved`/`OnOrderChanged`/
     `OnShapeAdded` испускаются частично**, и **редактор не подписан**;
     `m_foreignBoundsDirty` сброшен вручную. *(Проверено целевой пробой.)*
7. **Рендер.** Следующий кадр `EditorWindow::Update`→`EditorView::Render`
   перечитывает `Picture`; `DrawShapeList`, `DrawCanvas`, `DrawSelectionFrame`;
   `ForeignBounds` пересчитается по `m_foreignBoundsDirty`. 
8. **Undo** (`Ctrl+Z`, `UndoHistory::Undo`→`Unexecute`): обратный `m_collapsed`
   (re-вставить группу; если `childId` — вынуть продвинутого и вернуть в
   группу); обратный `m_removed` (`InsertIntoParent`); `m_executed=false`.
   `EditorController::PruneInvalidSelection`. `m_lastError` при исключении.
9. **Redo** (`Ctrl+Y`/`Ctrl+Shift+Z`, `UndoHistory::Redo`→`Execute`):
   повторяет удаление по `m_ids`. 

**to-be (дополнительно, не реализовано).** Явная **нормализация выбора** перед
созданием команды; определить, **восстанавливать ли** выбор (на продвинутых
детях/родителе) после авто-распада вместо `clear()`; гарантировать инвариант
«группа <2 не существует»; см. §6. 

---

## 5. Новые взаимодействия / изменения связей

**Уже существуют (as-is), не новые:** `Input→EditorController` (`toggle`,
список); `EditorController→DeleteShapesCommand`; `Commands→Picture`
(`TakeShape/InsertShape`); `Commands→GroupShape` (`TakeChild/InsertChild`);
`Picture→IShape` события; `EditorController→PruneInvalidSelection`;
`m_foreignBoundsDirty`; `Picture→Persistence`. 

**Что может понадобиться (to-be, не реализовано):**

1. `EditorController → Commands`: передать **нормализованный** `ids`
   (убрать id, чей предок тоже в выборе; определить приоритет предок/потомок);
   возможно отдельный вход для «удалить внутри группы» vs «удалить группу». 
2. `Commands → Picture/GroupShape`: использовать `FindParentGroup`, `FindTopLevelOwner`, `GetShapeIndex` для восстановления; возможно единый
   `Picture::RemoveShape(id)` вместо двух путей top-level/`GroupShape`.
   **Сейчас `Picture::TakeShape` только top-level; nested — `GroupShape::TakeChild`.**
3. **`GroupShape` инвариант.** Сейчас `GroupShape::TakeChild` **не** сообщает и
   **не** сворачивает; авто-распад — в `DeleteShapesCommand`. Если требование
   должно выполняться **всегда**, возможно перенос/дублирование свёртки `<2` в
   `GroupShape`/`Picture`, либо явный контракт. (Сейчас `AddChild` может создать
   1-child группу.)
4. `EditorController → View`: выбор/подсветка после авто-распада; `EditorView`
   читает `GetSelectedIds`. (Сейчас `clear()`.)
5. `m_foreignBoundsDirty` / snap hit-test: инвалидировать при изменении дерева;
   возможно использовать **существующие** `Picture::OnShapeRemoved`/
   `OnOrderChanged`/`OnShapeAdded` (сейчас не используются редактором!), но
   **сейчас они эмитируются неполно**: `OnShapeRemoved` только top-level
   `Picture::TakeShape`, не nested `GroupShape::TakeChild`; `OnOrderChanged`
   только `MoveShapeToIndex`. Расширить `ForeignBounds` на вложенные shapes. 
6. `Picture`-события → `EditorController`/`EditorView`: подписаться вместо
   ручной инвалидации/поллинга (сейчас только тесты). 
7. **Persistence.** Авто-распада нет отдельно; после удаления сохраняем
   итоговое дерево `shapes v3`. Парсер **не** запрещает группы с <2 в файле.
   `LoadDocument` чистит `UndoHistory`. 
8. **`UndoHistory::Execute`**-контракт «примени, затем зарегистрируй» сохранить;
   не менять без учёта §6. 

---

## 6. Архитектурные риски / вопросы, проверить до реализации (≥2)

### Р1. Корректность **каскадного авто-распада** и **порядка Undo/Redo**
- Авто-распад `<2` транзитивен (свёртка внутренней группы меняет число детей
  родителя; продвинутый ребёнок может сам быть группой). `m_removed` +
  `m_collapsed` — **два** списка; undo восстанавливает `m_collapsed` (reverse)
  затем `m_removed` (reverse); продвинутый `childId` re-вынимается
  `TakeFromParent(parentGroupId=...)`. `parentGroupId` может ссылаться на
  группу, которая **сама** свёрнута/удалена. **Нужно доказать** порядок и
  корректность для произвольной глубины + одновременных удалений на разных
  уровнях + `Redo`. (Точечные пробы §7 показали работоспособность на примерах,
  но **исчерпывающего теста** в коде нет.) 
- `m_executed` + `m_removed/m_collapsed.clear()` при `Unexecute` + пересчёт в
  `Execute`. `UndoHistory::Execute` **не** вызывает `Execute`. **Не** менять
  контракт «примени → зарегистрируй» без проверки. 
- **Связано с `editor-architecture.md §6.3`.** 

### Р2. Семантика выбора «предок + потомок» одновременно и что после удаления
- `m_selectedIds` может содержать id группы **и** id её вложенного ребёнка.
  `DeleteShapesCommand`: `ids.contains(groupId)` → удаляется вся группа, не
  заходит внутрь; id ребёнка в `ids` игнорируется. **Неоднозначно** относительно
  требования «несколько фигур на разных уровнях». **Нужно** определить правило
  (предок побеждает? ошибка? удалять и группу и ребёнка как одно?) и тест. 
- `GetSelectionBounds`, `ForeignBounds`, `AppendShapeListRows`, snap используют
  текущее дерево; после авто-распада выбранные id могут исчезнуть/переехать.
  Сейчас `m_selectedIds.clear()` + `PruneInvalidSelection`; **to-be** — явная
  политика восстановления. `GetShapeBounds(id)` **бросает** `invalid_argument`,
  если id уже удалён. 

### Р3. Инвариант «группа с <2 фигурами не существует» держится не везде (as-is)
- Свёртка `<2` реализована **в `DeleteShapesCommand`**, а `GroupShape::AddChild`/
  `TakeChild`/`SetBounds`/`GroupShapesCommand`/`UngroupShapeCommand`/
  `DocumentSerializer::Load` её не гарантируют. `GroupShapesCommand` требует
  ≥2 на входе; `UngroupShapeCommand` выводит детей. Проверить: создаётся ли
  1-child группа другими путями/после `Load`/после `Undo`. (to-be: единый
  инвариант.) 

### Р4. Кэши/инвалидация и двойная система событий (as-is)
- `m_foreignBoundsDirty` ручной; `ForeignBounds` только top-level non-selected;
  `Picture::OnShape*`/`OnOrderChanged` не потребляются редактором; рендер
  поллит. После авто-распада нужно гарантировать свежесть.
- **Неполная эмиссия событий.** `OnShapeRemoved` только `Picture::TakeShape`
  (top-level); `GroupShape::TakeChild/InsertChild` (nested + авто-распад) **не**
  эмитит `Picture`-сигналы; `OnOrderChanged` только `MoveShapeToIndex`, не
  `DeleteShapesCommand`. Если to-be завязать на события, нужно усилить. (`editor-architecture.md
  §6.3`.) 

### Р5. Выбор невалиден после удаления/Undo (as-is)
- ids удалённых/перемещённых фигур в `m_selectedIds`; `PruneInvalidSelection`
  только `ContainsShape`; `GetShapeBounds` бросает. Порядок `clear()` vs
  `PruneInvalidSelection`. 

### Р6. Граница ответственности `EditorWindow`/`EditorController` (as-is)
- `EditorWindow` также hit-test + `controller.Undo/Redo`. Для усложнения выбора
  риск размытия. (`editor-architecture.md §6.1`.) 

---

## 7. Явное разделение **as-is** (текущее состояние) и **to-be** (предполагаемые изменения)

### 7.1 as-is — уже реализовано (подтверждено кодом + целевыми пробами)

- **Выделение вложенных фигур.** `FindDeepestShapeAt` рекурсивно;
  `FindParentGroup`/`FindTopLevelOwner` рекурсивно; `GroupShape::FindChild`
  рекурсивно; `m_selectedIds` содержит вложенные id; toggle; список слоёв с
  `depth`. 
- **Несколько фигур на разных уровнях.** `m_selectedIds` → `unordered_set ids`;
  `DeleteFromGroup` проверяет `ids` на каждом уровне. 
- **Авто-распад группы <2.** `GetChildCount()==0` и `==1`; продвижение
  единственного ребёнка; **каскад**; для `nested` и top-level. `<2` == `0/1`.
- **Обратимость.** `DeleteShapesCommand::Unexecute`; `m_removed` (владение
  `unique_ptr`, `parentGroupId`, `index`); `m_collapsed` (`group`, `index`,
  `childId`, `parentGroupId`); обратный порядок; `Undo` восстанавливает
  фигуры + структуру; `Redo` повторяет. 
- **Командный паттерн + Undo/Redo.** `ICommand`, `UndoHistory`, одна команда =
  одно действие; `redo.clear()`; `Clear()` на новом/загруженном документе;
  Ctrl+Z/Ctrl+Y/Ctrl+Shift+Z; `PruneInvalidSelection`. 
- **`DeleteShapesCommand` уже существует** и покрыт тестами (`Tests/UndoRedoTests.
  cpp`, `Tests/GroupTests.cpp`). 

**Целевые пробы (собрано против `libeditor.a`+`libcore.a`, 108/108 тестов
проходят):** 
- `G1=[A,B,G2=[C,D],E]`, `Z`; delete `C`+`A`+`Z` → `G1=[B,D,E]`; Undo→исходно;
  Redo→`G1=[B,D,E]`. 
- `G1=[H=[X,Y],B]`; delete `X`+`B` → inner `H` сворачивается→`Y`, `G1` сворачивается
  → top-level `Y`; Undo→исходно; Redo→`Y`. 
- `G1` + `G1.A` + `G1.G2.C`; delete `G1,A,C` → пусто; Undo→исходно. 
- Controller list toggle `C`+`A`+`Z`; `DeleteShape`; Undo; Redo. 

### 7.2 to-be — предполагаемые изменения (НЕ реализованы)

См. §3 («изменить»), §5, §6. Кратко: нормализация выбора; явная политика выбора
после авто-распада; доказательство каскада+порядка undo; **инвариант <2 на
уровне модели**; инвалидация snap/hit-test; возможное использование событий
`Picture`; правило предок+потомок; поведение `Persistence` для групп <2;
сохранение контракта `UndoHistory`. Ничего из §7.2 в коде сейчас нет.

### 7.3 Что **не** является новым требованием (не выдаём за новое)
Выделение вложенных + многоуровневый выбор; рекурсивное удаление; авто-распад
<2; обратимость Undo/Redo; `DeleteShapesCommand`; `m_collapsed`. 

---

## 8. Приложение (fallback задания): анализ добавления **слоёв** (layers)

Так как описанное вложенное удаление **уже реализовано**, по условию задания
дополнительно приведён анализ **добавления слоёв**. **Это to-be; ничего из §8
не реализовано**, `shapes::Picture` сейчас **не имеет слоёв**. (Группы
`GroupShape` — **ортогональное** понятие вложенности, **не** слои.) 

**Что потребуется изучить/изменить:**

| Компонент | Изменение (to-be) | Причина |
|---|---|---|
| **Document (`Picture`)** | новая модель **Layer** + `std::vector<Layer>` вместо/в дополнение к плоского `m_shapes`; порядок слоёв; `m_activeLayer`; видимость `visible`; (`locked`?) | точка владения фигурами |
| **Shape model** | `IShape` без изменений; фигуры принадлежат слою; (`layerId`?) | слой содержит фигуры |
| **EditorController** | `CreateLayer`, `DeleteLayer`, `SetLayerVisible`, `MoveShapeToLayer`, `SetActiveLayer`, `MoveLayer`; выбор видимого/активного; `ForeignBounds` учитывает видимость; `GetShapeListRows` + слой; новые `UiCommand` | управление слоями + обратимые команды |
| **Commands** | `AddLayerCommand`, `DeleteLayerCommand`, `SetLayerVisibleCommand`, `MoveShapeToLayerCommand`, `MoveLayerCommand`, `RenameLayerCommand`; снимки слоёв + принадлежности + индексов для Undo/Redo | обратимость |
| **Input** | кнопки/меню + `UiCommand::*Layer`; drag в списке слоёв; переключатель видимости; hit-test учитывает видимость/слой | UI |
| **View** | `DrawShapeList`/список слоёв; рисовать только `visible`; индикатор активного слоя; не рисовать скрытые | отображение |
| **EditorLayout** | геометрия панели слоёв | место UI |
| **Rendering** | ничего принципиально; `Picture::DrawPicture` итерирует слои по порядку, пропускает `!visible`; `PushRotation` на фигуры без изменений | вывод |
| **EditorGeometry** | `ForeignBounds`/hit-test только видимые + нужный слой; snap к видимым | привязка/попадание |
| **Persistence** | **`shapes` v3 → v4**: слои, видимость, порядок; обратная совместимость чтения v1–v3 (один неявный слой); `ShapeSavingVisitor` | формат |
| **App/FilePrompt** | почти без изменений | — |

**Пользовательский сценарий (to-be).** «Создать слой»→`AddLayerCommand`;
«скрыть слой»→`SetLayerVisibleCommand(false)` (не рисуется, не участвует в
hit-test/snap; не удаляется); «переместить фигуру в слой X»→`MoveShapeToLayerCommand`
(вынуть из текущего списка, вставить в список слоя, запомнить `from`/`to` +
индексы; Undo возвращает; Redo повторяет); «удалить слой»→`DeleteLayerCommand`
(снимок слоя + фигур + индекс; Undo восстанавливает). 

**Новые взаимодействия.** `EditorController→Picture` (слои); `Commands→Picture`
(слои); `View→Picture` (видимость); `EditorController→EditorView`; `Persistence↔
Picture` (схема v4); hit-test/snap фильтрация. **Связи групп `GroupShape`
остаются внутри слоя.** 

**Риски (to-be).** ортогональность `GroupShape` vs `Layer`; что такое
«удалить слой с фигурами»; активный слой и выбор; видимость vs блокировка;
z-order слоёв + порядок внутри; обратимость перемещения между слоями + порядок
undo; миграция `Picture::m_shapes`→`Layer`, тесты, `ForeignBounds`, сериализация
v3→v4. 

---

## 9. Использованные источники в коде (примеры)

- [`Editor/Controller/EditorController.cpp`](Editor/Controller/EditorController.cpp):
  `OnCommand`, `DeleteSelected`, `PruneInvalidSelection`, `Undo/Redo`,
  `ForeignBounds`, `CancelGesture`, `GroupSelected/UngroupSelected`,
  `GetShapeListRows`, `OnListRow*`. 
- [`Editor/Commands/Commands.cpp`](Editor/Commands/Commands.cpp):
  `DeleteShapesCommand::{Execute,Unexecute,DeleteFromTopLevel,DeleteFromGroup,
  InsertIntoParent,TakeFromParent}`; `GroupShapesCommand`,`UngroupShapeCommand`. 
- [`Editor/Commands/UndoHistory.cpp`](Editor/Commands/UndoHistory.cpp). 
- [`Picture/model/Picture.cpp`](Picture/model/Picture.cpp): `TakeShape`,
  `InsertShape`, `FindParentGroup`, `FindTopLevelOwner`, `FindDeepestShapeAt`,
  `FindShapeById`, `OnShapeRemoved`, `OnOrderChanged`, `SubscribeToShapeEvents`,
  `ReplaceWith`. 
- [`Shape/model/GroupShape/GroupShape.cpp`](Shape/model/GroupShape/GroupShape.cpp):
  `TakeChild`,`InsertChild`,`TakeChildren`,`AddChild`,`GetChildCount`,`FindChild`,
  `GetBounds`,`SetBounds`,`Move`,`SetColor`,`RotateAround`,`HasRotation`,`Clone`. 
- [`Shape/model/IShape/IShape.cpp`](Shape/model/IShape/IShape.cpp),
  [`Shape/model/Shape/Shape.cpp`](Shape/model/Shape/Shape.cpp). 
- [`Picture/model/DocumentSerializer.cpp`](Picture/model/DocumentSerializer.cpp). 
- [`Editor/Input/EditorWindow.cpp`](Editor/Input/EditorWindow.cpp),
  [`Editor/View/EditorView.cpp`](Editor/View/EditorView.cpp),
  [`Editor/View/EditorLayout.cpp`](Editor/View/EditorLayout.cpp),
  [`Editor/Geometry/SelectionFrame.cpp`](Editor/Geometry/SelectionFrame.cpp),
  [`Editor/Geometry/SnapEngine.cpp`](Editor/Geometry/SnapEngine.cpp). 
- Полная C3 + честные замечания: [`editor-architecture.md`](editor-architecture.md),
  [`diagram/editor-architecture.dot`](diagram/editor-architecture.dot). 
- Тесты: `Tests/UndoRedoTests.cpp`, `Tests/GroupTests.cpp`,
  `Tests/MultiSelectionTest.cpp`, `Tests/EditorControllerTest.cpp`, ...

---

*Анализ построен на текущем состоянии рабочего дерева `lab2/task1`; **никакие
правки кода не вносились**. Всё, что относится к **to-be**, явно помечено как
нереализованное.*
