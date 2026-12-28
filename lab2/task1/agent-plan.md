# План изменений: добавить слои (layers)


## 0. Цель требования и границы

**Новое требование.** Добавить **слои** в графический редактор: именованные,
упорядоченные контейнеры фигур внутри документа.

Минимальный набор фич (to-be):

1. Слой `Layer` как реальный объект модели; фигуры принадлежат ровно одному слою.
2. Упорядоченный список слоёв; **порядок слоёв = z-order между слоями**, внутри
   слоя сохраняется существующий порядок фигур (z-order внутри слоя).
3. Активный слой (`active layer`): новые фигуры создаются в нём.
4. Видимость слоя `visible`: скрытый слой не рисуется, не участвует в hit-test,
   выделении, snapping и `ForeignBounds`, но не удаляется.
5. Операции: создать слой, удалить слой, переименовать, переупорядочить слой,
   переместить фигуру(ы) в другой слой, сделать слой активным, переключить видимость.
6. **Все** обратимые операции над слоями идут через `editor::ICommand` +
   `editor::UndoHistory` (`Undo`/`Redo`), одно действие = одна команда.
7. Сохранение/загрузка: формат документа `shapes v3 → v4`, со слоями,
   видимостью, порядком; обратное чтение v1–v3 как один неявный слой.
8. `locked` (блокировка слоя) — **рекомендуемое** расширение, не строго обязательное
   (в `change-impact.md`/`new.md` помечено `locked?`). См. §5.3.

**Не меняем (границы из `AGENTS.md`).**

- Архитектурные границы `core` / `editor` / `frontend_sfml` (`CMakeLists.txt`):
  модель документа и фигур — в `core`; команды, undo, контроллер, геометрия выделения,
  раскладка — в `editor`; SFML/рендер/ввод/приложение — в `frontend_sfml`.
- Не обходить `editor::ICommand` / `editor::UndoHistory`.
- Не смешивать View и Model: `editor::EditorView` (`frontend_sfml`) только читает
  `editor::EditorController` + `shapes::Picture` и рисует; вся мутация модели —
  через `EditorController` + команды. `editor::layout` остаётся чистой геометрией.
- `gfx::ICanvas` **не трогаем** (см. §8).
- Модель фигур **не трогаем**: `shapes::IShape`, `shapes::Shape`, `shapes::GroupShape`,
  `shapes::IShapeGeometry`, `shapes::ShapeFactory`, `shapes::IShapeVisitor`,
  `shapes::ShapeDrawingVisitor` (`Shape/...`, `Graphics/...`, `core`). Слой —
  **ортогональное** понятие, не `IShape`, не участник `IShapeVisitor`.
- `editor::UndoHistory`, `editor::ICommand` **не трогаем** (см. §7).

---

## 1. Что уже есть (as-is), на что опираемся

Проверено чтением кода. Точные имена — реальные.

### 1.1 Документ `shapes::Picture` (`Picture/model/Picture.{h,cpp}`, `core`)

- Владеет `std::vector<std::unique_ptr<IShape>> m_shapes` (**плоский** список
  **верхнего уровня**; внутри `shapes::GroupShape` дети вложены). Порядок в векторе =
  z-order; **последний = верхний**. `Picture::DrawPicture` рисует `m_shapes` по порядку.
- **Слоёв нет** (это явно отмечено в `change-impact.md`, `new.md` §8).
- Создание: `AddShape(id,color,geometry)`, `AddShape(const IShape&)`, `AddShape(unique_ptr<IShape>)`,
  `InsertShape(index, unique_ptr<IShape>)`; уникальность id по всему дереву
  (`ContainsShape`→`FindShapeById`, `FindChild`; `Picture::AddShape` бросает
  `std::invalid_argument`); id фигур генерируются `shapes::ShapeFactory::GenerateShapeId()`
  (`"shape-N"`). `m_canvas` хранится, но **не используется** для отрисовки.
- Извлечение: `TakeShape(id)` (**только top-level**; снимает подписки `m_shapeSubscriptions`,
  шлёт `OnShapeRemoved`), `DeleteShape`, `Clear`, `ReplaceWith(vector<unique_ptr<IShape>>)`.
- Доступ: `GetShapes()` (оба перегруженных: `const&`/`&` к `vector<unique_ptr<IShape>>`),
  `GetShapesCount()` (**число top-level**), `GetShape`, `FindShapeById` (рекурсивно по группам),
  `ContainsShape`, `GetShapeBounds`, `GetShapeIndex(id)` (**top-level only**; `m_shapes.size()`
  если не найдено), `FindShapeIndex`.
- Поиск владения: `FindTopLevelShape`, `FindTopLevelOwner`, `FindParentGroup`.
- Попадание: `FindShapeAt(x,y)`, `FindDeepestShapeAt(x,y)` — обход `m_shapes` **в обратном
  порядке** (верхние первыми), рекурсия в `GroupShape::GetChildren` (тоже с конца);
  учитывают только `IShape::Contains`.
- Z-order: `MoveShapeToIndex(id,index)` — top-level **или** `GroupShape::MoveChildToIndex`
  внутри группы; шлёт `OnOrderChanged`.
- Геометрия: `SetShapeBounds`, `MoveShape`, `MovePicture`, `ChangeColor`, `ChangeShape`.
- Сигналы (Boost.Signals2): `OnShapeAdded`, `OnShapeRemoved`, `OnShapeMoved`,
  `OnShapeColorChanged`, `OnShapeGeometryChanged`, `OnOrderChanged`. Подписки фигур
  (`OnMove/OnColorChanged/OnGeometryChanged`) прокидываются на сигналы документа.
- Копирование: копирующий конструктор **глубоко клонирует** фигуры
  (`IShape::Clone`), переподписывается; `operator=` удалён.

### 1.2 Модель фигур (`Shape/...`, `core`)

- `shapes::IShape`: `GetId/GetColor/GetGeometry/SetGeometry/GetShapeName/SetColor`,
  `GetBounds/SetBounds`, `GetLocalBounds/SetLocalBounds`, `GetAngle/SetAngle`,
  `HasRotation`, `Move`, `RotateAround`, `Contains`, `AsGroup`, `Draw`, `Accept`,
  `Clone`; сигналы `OnMove/OnColorChanged/OnGeometryChanged`.
- `shapes::Shape` (одинарная фигура + `IShapeGeometry`), `shapes::GroupShape`
  (`m_children`, `AddChild/InsertChild/TakeChild/TakeChildren/MoveChildToIndex`,
  `GetChildCount`, `FindChild`, `GetBounds`=union, `SetBounds` scale, `Move`, `SetColor`,
  `RotateAround`, `Clone` глубоко, `AsGroup`). **Вложенность групп внутри слоя.**
- `shapes::ShapeDrawingVisitor` рисует рекурсивно (`Shape`,`GroupShape`), `PushRotation/
  PopRotation`. Слои здесь не участвуют.

### 1.3 Команды и undo (`Editor/Commands/*`, `editor`)

- `editor::ICommand { Execute(); Unexecute(); }` (`ICommand.h`).
- `editor::UndoHistory { Execute(unique_ptr<ICommand>); Undo(); Redo(); Clear();
  CanUndo(); CanRedo(); }`. **`UndoHistory::Execute` НЕ вызывает `Execute()`** —
  вызывающий (контроллер) сначала делает `command->Execute()`, затем
  `m_history.Execute(std::move(command))`; `Undo()`→`Unexecute()`, `Redo()`→`Execute()`;
  `Execute` чистит redo-стек.
- Контроллерный паттерн: `try { command->Execute(); m_history.Execute(std::move(command)); }
  catch (const std::exception& e) { m_lastError = e.what(); }`.
- `editor::ShapeState { id; localBounds; angle; group; }`, `CaptureShapeStates`,
  `ApplyShapeStates`.
- Существующие команды (`Commands.h/.cpp`): `AddShapeCommand`, `DeleteShapesCommand`
  (рекурсивное удаление внутри групп, авто-распад <2, `m_removed`+`m_collapsed`,
  `m_executed`, восстановление в обратном порядке, `InsertIntoParent`/`TakeFromParent`,
  `parentGroupId`+`index`), `GroupShapesCommand`, `UngroupShapeCommand`, `MoveShapesCommand`,
  `ResizeShapesCommand`, `RotateShapesCommand`, `ChangeColorCommand`, `ReorderShapesCommand`.
- **Инвариант «группа ≥2» держится только в `DeleteShapesCommand`, не в `Picture`.**

### 1.4 Контроллер (`Editor/Controller/EditorController.{h,cpp}`, `editor`)

- `m_document` (`shapes::Picture&`), `m_selectedIds`, `m_history`, `m_tool`, `m_canvasSize`,
  `m_filePath`, `m_lastError`, жесты `m_move/m_resize/m_rotate/m_create`, `m_listDraggedId`,
  `m_listScroll`, `m_activeGuides`, кэш `m_foreignBoundsCache`+`m_foreignBoundsDirty`.
- `OnCommand(editor::UiCommand)`, `OnPointerPressed/Moved/Released`, `OnCancel`,
  `OnCanvasResized`, `OnListRowPressed(row,toggle)`, `OnListRowMoved(row)`, `OnListRowReleased`,
  `OnListScrolled`, `Undo/Redo/CanUndo/CanRedo`, `GroupSelected/UngroupSelected`,
  `DeleteSelected`, `ChangeColor`, `AddShape` (создаёт в **top-level** `m_shapes`),
  `PruneInvalidSelection`, `CancelGesture`, `ConstrainToCanvas`, `ForeignBounds`, `SnapTo`
  (`editor::SnapEngine::Find`), `NewDocument`, `LoadDocument`, `SaveDocument`,
  `HandleFilePrompt`, `OnOpenFileRequested/OnSaveFileRequested`.
- `editor::UiCommand` (`EditorTypes.h`): `Select, DrawRectangle, DrawEllipse, DrawTriangle,
  DeleteShape, Group, Ungroup, NewDocument, OpenDocument, SaveDocument, ColorRed/Green/Blue/
  Black/White`. **Без полезной нагрузки.**
- `editor::ShapeListRow { id; parentId; depth; group; }`. `GetShapeListRows` —
  `AppendShapeListRows`, **top-level в обратном порядке**, вложенные дети (тоже обратно),
  `parentId`, `depth`, `group`. Панель сейчас называется **«Слои»**
  (`EditorView::DrawShapeList`, label `"Слои"`), но содержит **фигуры**, а не слои.
- **`ForeignBounds()`**: только **top-level** `m_document.GetShapes()`, **пропускает выбранные**
  id, кэш + `m_foreignBoundsDirty`. Snap — к top-level невыбранным. (Вложенные дети групп
  сейчас **не** snap-цели.)
- **Hit-test**: `FindShapeAt`/`FindDeepestShapeAt`; выбор top-level vs `deepestId`;
  `FindTopLevelOwner`; повторный клик → `pendingChildId` → `SelectOnly(deepestId)`;
  toggle (`Ctrl/Shift`) с `selectionInTopLevel`. Вложенные фигуры выделяемы; `m_selectedIds`
  может содержать id любого уровня. (См. `new.md` §4.0.)
- `GroupSelected` берёт только **top-level** id (`GetShapeIndex(id) < GetShapesCount()`).
- `Undo/Redo` → `PruneInvalidSelection()`, `m_foreignBoundsDirty=true`. `NewDocument`→
  `m_document.Clear()` + `m_history.Clear()`. `LoadDocument`→`DocumentSerializer::LoadFromFile`
  + `m_document.ReplaceWith(...)` + `m_history.Clear()`. `SaveDocument`→
  `DocumentSerializer::SaveToFile(m_document.GetShapes(), path)`.
- `LocateShape` (static helper в `EditorController.cpp`): `{parent,index,found}`, parent=nullptr
  → top-level; используется `OnListRowMoved`, требует **одного** родителя для source/dest.

### 1.5 Геометрия выделения (`Editor/Geometry/*`, `editor`)

- `editor::SelectionFrame` (хэндлы, `ApplyHandle`, `HitTest*`, `minShapeSize` в EditorTypes),
  `editor::SnapEngine::Find(moving, others, edges)`, `editor::GuideLine`, `editor::ResizeHandle`.
  Работают с `gfx::Rect`; слои не знают. Попадание/снап — через `ForeignBounds()`/`FindShapeAt*`
  контроллера (см. §6).

### 1.6 Раскладка и ввод/вью (`editor` + `frontend_sfml`)

- `editor::layout` (`Editor/View/EditorLayout.{h,cpp}`, **`editor`**): `Toolbar`, `HitTestToolbar`,
  `CanvasBounds`, `StatusBarBounds`, `ShapeListBounds/RowsBounds/RowBounds`, `HitTestShapeList`,
  `shapeListWidth=210`, `shapeListRowHeight=30`, …, `CanvasBounds` вычитает `shapeListWidth`.
- `editor::EditorWindow` (`frontend_sfml`): SFML-события → сигналы `OnCommand(UiCommand)`,
  `OnPointer*`, `OnCancel`, `OnCanvasResized`, `OnListRowPressed/Moved/Released`, `OnListScrolled`,
  `OnPromptAccepted/OnPromptCancelled`; `OnListRowPressed` возникает по `layout::HitTestShapeList`;
  `m_dragStartedOnCanvas`, `IsInShapeList`. `editor::FilePrompt` (`FilePromptMode{Open,Save}`,
  `AppendCodepoint/EraseLastCharacter`, `FilePromptView`) — переиспользуемый текстовый ввод
  для путей.
- `editor::EditorView` (`frontend_sfml`, **только чтение**): `Render(...)`, `DrawCanvas`
  (`document.DrawPicture`), `DrawSelectionFrame`, `DrawGuides`, `DrawShapeList` (сейчас
  фигуры+иконки+scroll, header «Слои»), `DrawDraft`, `DrawStatusBar`, `DrawFilePrompt`.
- `editor::EditorSession` (`frontend_sfml`): владеет `Picture`+`EditorController`+`EditorWindow`
  +`EditorView`, `ConnectSignals()` прокидывает сигналы окна в контроллер;
  `UiCommand::NewDocument/OpenDocument` перехватываются → `OnNewDocumentRequested`/`OnOpenDocumentRequested`.
- `editor::EditorApp` + `main.cpp`; `gfx::NullCanvas` для документа в сессии.

### 1.7 Сериализация (`Picture/model/DocumentSerializer.{h,cpp}`, `core`)

- `shapes::DocumentSerializer::Save(vector<unique_ptr<IShape>>, ostream)`, `SaveToFile(...,path)`,
  `Load(istream)→vector<unique_ptr<IShape>>`, `LoadFromFile(path)`. `shapes::DocumentError`.
- Текстовый формат `shapes vN`: header `shapes <version>`; `fileVersion=3`, `firstVersion=1`,
  `groupedVersion=2`, `rotatedVersion=3`. `shape <type> <id> <x> <y> <w> <h> <#RRGGBB> [angle]`;
  `group <id> [angle] … end` (вложенно, indent); `ShapeSavingVisitor`. `ShapeFactory::IsSupported`
  (`rectangle/ellipse/triangle/line`); `ParseNumber`, `ParseColor`, `Fail`, `Split`; `\r` strip;
  комментарии `#`; **глобальная уникальность id** (`identifiers`); группа должна быть закрыта `end`;
  нет проверки «группа ≥2». `Split` режет по пробелам. **Слоёв нет.**
- `Picture::ReplaceWith(vector<unique_ptr<IShape>>)`. `LoadDocument`→`ReplaceWith`.
- `Save` сейчас получает `m_document.GetShapes()`, т.е. **сырой список фигур**, а не `Picture`.

### 1.8 Рендеринг (`Graphics/*`, `Picture/view/*`, `core`+`frontend_sfml`)

- `gfx::ICanvas`: `SetColor`, `MoveTo/LineTo`, `Fill`, `FillEllipse`, `DrawEllipse`, `DrawText`,
  `PushRotation/PopRotation`. Реализации `gfx::CanvasSvg`, `gfx::NullCanvas` (`core`),
  `gfx::SfmlCanvas` (`frontend_sfml`). Порядок отрисовки = порядок вызовов. **API слоёв нет.**

### 1.9 Сборка и тесты (`CMakeLists.txt`, `Tests/`)

- `core`, `editor`, `frontend_sfml`, `task4`, `task4_tests`. `CMAKE_CXX_STANDARD 26`.
- Тесты Catch2 (`Catch/Catch.hpp`): `Tests/ShapeTests, ObserverTest, DocumentTests,
  EditorControllerTest, EditorLayoutTest, FilePromptTest, GroupTests, RotationTests,
  MultiSelectionTest, ShapeListTest, SnapTest, UndoRedoTests`. (`frontend_console`/
  `InterfaceIO` в репозитории нет; в `cmake-build-debug` есть устаревшие артефакты.)
- Ключевые инварианты, которые тесты фиксируют и которые **нельзя ломать**:
  - `DocumentTests`: round-trip, порядок, вложенные группы, ошибки формата, версии 1/2/3,
    `ReplaceWith`, `MoveShapeToIndex`, `OnOrderChanged`, `OnShapeMoved`; **`picture.GetShapes()`**,
    `picture.GetShapes().back()/.front()`, `SaveToText(picture.GetShapes())`, `GetShapeIndex`.
  - `ShapeListTest` («Список слоёв…»): верхняя строка = верхний, reorder через
    `OnListRowMoved`, один `document`, `GetShapesCount`, `GetShapes().back/.front`, scroll.
  - `GroupTests`, `UndoRedoTests`, `MultiSelectionTest`, `SnapTest`, `RotationTests`,
    `ObserverTest`, `EditorControllerTest`, `FilePromptTest`, `EditorLayoutTest`.

---

## 2. Терминология и снятие неоднозначности

- **z-order / «порядок слоёв»** — сейчас `Picture::MoveShapeToIndex` + `ReorderShapesCommand`
  («порядок слоёв» в тестах, заголовок «Слои»). **Это ordering ФИГУР, а не `Layer`.**
  После введения `Layer` уточняем термины:
  - **ordering фигур (z-order)** — порядок внутри `Layer::m_shapes` (+ внутри `GroupShape`);
  - **ordering слоёв** — порядок `Picture::m_layers` (отдельная ось), новая `MoveLayer`.
- Панель справа сейчас «Слои», но это **список фигур**. В to-be разводим:
  **«Слои»** = список `Layer`, **«Фигуры»** = список фигур активного слоя (см. §9).
- `GroupShape` **не** слой; **ортогональность `GroupShape` vs `Layer`** (риск из `new.md` §8):
  слой — контейнер верхнего уровня в документе; группа — фигура внутри слоя; вложенные группы
  остаются **внутри одного слоя**; связи групп не пересекают границу слоя.

---

## 3. Архитектурное решение: модель слоя (to-be)

### 3.1 Новый класс `shapes::Layer` (`core`)

Новый файл `Picture/model/Layer/Layer.{h,cpp}` (или `Picture/model/Layer.{h,cpp}`), namespace
`shapes`, регистрируется в `add_library(core …)`. **Не наследник `IShape`.**

Поля (as-is → to-be):
- `std::string id;` — уникальный в пределах документа; **отдельное пространство имён от id
  фигур**; генерация `"layer-N"` (как `ShapeFactory::GenerateShapeId`→`"shape-N"`, но своя
  функция; коллизии проверяются по `Picture`).
- `std::string name;` — отображаемое имя (UTF-8); пустое → дефолт `"Слой N"`/`"Layer N"`.
- `bool visible = true;`
- `bool locked = false;` (рекомендуемое, §5.3).
- `std::vector<std::unique_ptr<IShape>> m_shapes;` — **владение верхнеуровневыми фигурами
  этого слоя** (то, что сейчас лежит в `Picture::m_shapes`).

API (to-be, аналог `GroupShape`, но без `IShape`):
- доступ `GetId/GetName/SetName/IsVisible/SetVisible/IsLocked/SetLocked`;
- `GetShapes()` (`const&`/`&`), `GetShapeCount`, `FindShape`, `AddShape`, `InsertShape(index,…)`,
  `TakeShape(id)`, `MoveShapeToIndex`, `ContainsShape`;
- `std::unique_ptr<Layer> Clone() const;` — **глубокий** клон (каждая `IShape::Clone`, включая
  вложенные `GroupShape`), копия `id/name/visible/locked`. Нужен для снимка `DeleteLayerCommand`.
- (shape-сигналы фигур по-прежнему прокидывает `Picture`; `Layer` их не дублирует.)

### 3.2 Миграция `Picture` (`Picture/model/Picture.{h,cpp}`)

**Выбранная модель (recommended): владение переносится в `Layer`.**

- `Picture::m_shapes` → `std::vector<std::unique_ptr<shapes::Layer>> m_layers;`
  (`new.md` §8 предлагает `std::vector<Layer>`; у нас `unique_ptr<Layer>` — как с фигурами;
  выбор зафиксировать при реализации, см. §10.1).
- `std::string m_activeLayerId;` (или индекс; **id надёжнее** при reorder/delete; см. §10.3).
- **Инварианты (to-be, формализуем и тестируем):**
  - `m_layers.size() >= 1` всегда; **нельзя удалить последний слой**.
  - Ровно один **активный** слой; `m_activeLayerId` всегда указывает на существующий слой.
  - id слоёв уникальны; id фигур уникальны **глобально по всем слоям и внутри групп**
    (как сейчас; `AddShape`+`DocumentSerializer`), фигура принадлежит ровно одному слою.
  - Порядок фигур внутри слоя сохраняется; порядок слоёв — ось z между слоями.
  - Группы (`GroupShape`) не выходят за границу слоя; вложенность групп — внутри слоя.

### 3.3 Совместимость `Picture` API (ключевое для минимизации правок)

Сейчас `Picture::m_shapes` — вектор `unique_ptr`, и на него опираются `Commands`, `EditorView`,
`DocumentSerializer`, тесты (см. §1.1, §1.9, §11). Чтобы **не переписывать всё**, предлагаем:

- **Сохранить семантику при одном слое.** Новый документ = один пустой слой `"layer-1"`
  (active). Все существующие методы продолжают работать, перенаправляясь в **активный/единственный**
  слой; при `m_layers.size()==1` поведение **идентично** текущему (проще сохранить зелёные тесты).
- **Сохранить имена и сигнатуры**, где возможно; добавить **overloads/новые методы** для слоёв.
- **Сплющенный read-only вид** вместо возврата ссылки на внутренний вектор:
  `GetShapes()` сейчас отдаёт `const std::vector<unique_ptr<IShape>>&`. Внутри слоёв отдавать
  ссылку на один общий вектор нельзя. Варианты (выбрать при реализации, §10.1):
  (a) `std::vector<IShape*> FlattenedShapes()`/`GetShapes()` возвращает **копию** non-owning
    указателей **в render-order по видимым слоям** (или по всем, если вызывающему нужно всё);
  (b) оставить имя `GetShapes()` для сплющенного вида; владение — `Layer::GetShapes()`.
  **Не** отдавать `unique_ptr&` наружу.
  Тесты, требующие правки: `DocumentTests`, `ShapeListTest`, `EditorControllerTest`,
  `FilePromptTest`, `MultiSelectionTest`, `UndoRedoTests` (см. §11.3). Семантика
  `GetShapesCount()`=число **top-level** сохраняется, но считается **по всем слоям** (или по
  активному — зафиксировать; рекомендуется **сумма по всем**, чтобы сохранить текущий смысл).

**Точечные добавления `Picture` (to-be, не ломая существующее):**

Слои:
- `GetLayers()` (`const&`/`&`), `GetLayerCount()`, `GetLayer(id)`, `FindLayer(id)`, `LayerIndex(id)`,
  `ContainsLayer(id)`, `GetActiveLayer()`, `GetActiveLayerId()`, `SetActiveLayer(id)`.
- `AddLayer(...)`, `InsertLayer(index, unique_ptr<Layer>)`, `TakeLayer(id)`, `RemoveLayer(id)`,
  `MoveLayer(id, toIndex)`, `SetLayerVisible(id,bool)`, `SetLayerLocked(id,bool)`, `RenameLayer(id,name)`.
- `AddLayer`/`SetActiveLayer`/… шлют новые сигналы (§7.4).

Принадлежность и перемещение фигур:
- `Layer& LayerOf(id)` / `FindLayerForShape(id)`, `GetShapeLayer(id)→layerId`.
- Существующие `AddShape`/`AddShape(unique_ptr)` → кладут в **активный слой**; новые overloads
  `AddShapeToLayer(layerId, …)`, `InsertShapeIntoLayer(layerId, index, unique_ptr<IShape>)`.
- `InsertShape(index, …)` — оставить для **активного слоя**, добавить вариант с `layerId`.
- `TakeShape(id)` — ищет top-level **по всем слоям**, удаляет из владеющего слоя (снимает подписки);
  **запоминать исходный `layerId` нужно вызывающему** (командам, см. §7.3).
- `MoveShapeToLayer(id, targetLayerId, index)` — перенос **верхнеуровневой** фигуры между слоями
  (+позиция внутри целевого; вытащить→вставить; сохранить подписки; шлёт order/layer-сигналы).
- `MoveShapeToIndex(id,index)` — reorder **внутри своего контекста** (слой для top-level; группа
  для детей), как сейчас, но индекс — внутри слоя/группы.
- `GetShapeIndex(id)` — индекс внутри слоя/группы; **новый** `LocateShape(id)→ShapeLocation{
  layerId; parentGroupId; index; found; }` (см. `LocateShape` в `EditorController.cpp`, перенести
  в `Picture`); `GetShapeIndex` больше не использовать как «top-level глобально».
- `FindShapeById`, `FindParentGroup`, `FindTopLevelOwner`, `FindTopLevelShape`, `ContainsShape` —
  обход **всех** слоёв.
- `FindShapeAt/FindDeepestShapeAt` — **пропускать невидимые слои**; порядок: слои сверху вниз
  (обратный), внутри слоя — как сейчас; (+фильтр `locked` на уровне контроллера, §6.3).
- `DrawPicture(canvas)` — **переписать на слои** (§8), **пропускать `!visible`**.
- `Clear()` — сброс к **одному пустому слою** (для `NewDocument`); `ReplaceWith` — замена
  содержимого: оставить `ReplaceWith(vector<unique_ptr<IShape>>)` (оборачивает в один слой,
  совместимость) **и** добавить `ReplaceWith(shapes::Document/… m_layers…)` + `SetLayers(…)`
  (§8.3). `m_shapeSubscriptions` пере-строить по всем слоям.
- Копирование `Picture` — клонировать **все** слои (`Layer::Clone`) и `m_activeLayerId`.

### 3.4 Неизменное

- `shapes::IShape`/`Shape`/`GroupShape`/`IShapeGeometry`/`ShapeFactory`/`IShapeVisitor`/
  `ShapeDrawingVisitor` **не меняются**. Слой не попадает в `IShapeVisitor`. Привязка фигуры
  к слою **не** хранится в `IShape` (членом) — принадлежность выводится из владения
  (`Layer::m_shapes` + `Picture::LocateShape`). (Альтернатива `IShape::layerId` — см. §10.2,
  **не рекомендуется**.)

---

## 4. Пользовательские сценарии (to-be) и отображение против реального кода

Каждый сценарий показан с привязкой к реальным методам и командам.

1. **Создать слой.** UI → `editor::EditorController::CreateLayer(name?)` → `AddLayerCommand`
   (создаёт пустой `Layer`, делает активным). Undo → удаляет пустой слой, восстанавливает
   прежний active. (`UiCommand::AddLayer`, см. §9.1.)
2. **Скрыть слой.** `SetLayerVisible(layerId,false)` → `SetLayerVisibleCommand(false)`. Слой
   **не рисуется**, **не** участвует в hit-test/snap/`ForeignBounds`, его фигуры **не**
   выделяемы (снимаются с выделения); слой **не удаляется**. Undo → снова видим.
   (`UiCommand::ToggleLayerVisible`, см. §9.1.)
3. **Переместить фигуру в слой X.** `MoveShapesToLayer(ids, targetLayerId)` →
   `MoveShapeToLayerCommand`. Вынуть из текущего списка/группы… (рекомендация §5.4: только
   **верхнеуровневые** фигуры; вставить в список целевого слоя; **запомнить `from`/`to` +
   индексы** + `layerId`; Undo возвращает на место; Redo повторяет). Как в `new.md` §8.
4. **Удалить слой.** `DeleteLayer(layerId)` → `DeleteLayerCommand`. Решение §5.1. Undo
   восстанавливает слой со всеми фигурами и порядком + прежний active.
5. **Переименовать.** `RenameLayer(layerId,name)` → `RenameLayerCommand`. (текстовый ввод, §9.3.)
6. **Переупорядочить слой.** `MoveLayer(layerId,toIndex)`/`MoveLayerUp/Down` → `MoveLayerCommand`.
   Undo — обратная перестановка. Ось z между слоями меняется; render перечитывает документ.
7. **Активный слой.** `SetActiveLayer(layerId)`. Новые фигуры → в активный слой
   (`EditorController::AddShape`, `AddShapeCommand`). Решение по undo §5.5 (рекомендация:
   **не** отдельная команда, но `DeleteLayerCommand`/`AddLayerCommand` восстанавливают active).
8. **(Рекомендуемое) Блокировка.** `SetLayerLocked(layerId,bool)` → `SetLayerLockedCommand`.
   Заблокированный слой рисуется, но его фигуры **не** выделяются/не редактируются; snapping к
   нему — оставить (зависит от решения §10.4); не путать с `visible`. §5.3.

**Отображение (view-state, не модель):** активный слой, видимость/блокировка — это **данные
документа** (`Layer`), но **выделение** и прокрутка — состояние `EditorController`;
`EditorView` только читает. View не мутирует модель.

---

## 5. Семантические решения (закрываем риски из `change-impact.md`)

### 5.1 «Удалить слой с фигурами»
**Решение (recommended): `DeleteLayerCommand` удаляет слой вместе с содержимым**, но операция
**обратима**: снимок `Layer::Clone()` + `index` + `activeLayerId` (before/after); `Unexecute`
вставляет слой обратно на `index` со всеми фигурами (включая вложенные группы) и восстанавливает
active. **Нельзя удалить последний оставшийся слой** (`m_layers.size()==1` → no-op/ошибка,
**не** создавать команду, как `GroupShapesCommand` при `<2`, см. `GroupTests`).
*Альтернатива* (не выбрана): при удалении переносить фигуры в соседний слой — отклонена как
менее предсказуемая для Undo. Выбор зафиксировать при реализации (§10.5).

### 5.2 Ортогональность `GroupShape` vs `Layer`
Слой **не** `IShape`; группировка работает **внутри** слоя; `GroupShapesCommand`/
`UngroupShapeCommand` получают `layerId`, сохраняют поведение (см. §1.3, `new.md` §3), при
распаде групп возвращают детей **в тот же слой** и позицию. Перенос между слоями переносит
**всю** верхнеуровневую фигуру (включая группу целиком), не отдельные дети (§5.4).

### 5.3 visibility vs locked
- `visible` — точно по требованию: скрытый не рисуется, не hit-test, не snap, не удаляется.
- `locked` — **отдельная ось** от `visible`, **рекомендуемое** расширение (`new.md` §8 `locked?`,
  `change-impact.md`). `locked` **не** влияет на рисование и `ForeignBounds`-источник (по
  умолчанию snap к locked разрешён — зафиксировать §10.4), но **запрещает выделение/правку**
  фигур слоя (hit-test для редактирования пропускает; команды над фигурами проверяют).
  По умолчанию `locked=false`. Если требование ограничивается `visible`, `locked` можно
  вынести в отдельную фазу. **Требуемый минимум — `visible`.**

### 5.4 Что можно перемещать в другой слой
**Рекомендация:** перемещать только **верхнеуровневые** фигуры (в т.ч. группу целиком).
Вложенные дети группы меняют слой только вместе с группой; для переноса отдельного ребёнка —
сначала `Ungroup`. (Иначе нужно отдельно переносить детей между `GroupShape` и слоями и
сложно учитывать ordering; см. риск `new.md` §8.) Зафиксировать при реализации (§10.6).

### 5.5 Активный слой и выбор
- Новые фигуры создаются в **активном** слое (`EditorController::AddShape`→`AddShapeCommand`
  получает `layerId = active`, запоминает его для Undo/Redo).
- **Нельзя создавать в скрытом/locked** активном слое: при активации скрытого — либо
  авто-показ, либо запрет; при скрытии активного — снять выделение и/или переключить active
  на видимый. **Рекомендация:** active всегда валиден; выделять можно только фигуры **видимых**
  (и, при `locked`, не-locked) слоёв; `m_selectedIds` чистится `PruneInvalidSelection`.
- **Группировка** (`GroupSelected`): только фигуры **одного слоя** (иначе пропустить/ошибка;
  §10.7). Перенос между слоями не смешивается с группировкой.
- **Active layer undo?** **Рекомендация:** смена active **не** отдельная `ICommand` (как
  выделение `m_selectedIds` — не undoable в текущем коде); но `AddLayerCommand`/
  `DeleteLayerCommand` сохраняют/восстанавливают `activeLayerId`. §10.3.

### 5.6 Ordering слоёв + ordering внутри + undo
- Ось z: `m_layers[0]` — **низ**, `m_layers.back()` — **верх**; render снизу вверх; hit-test сверху
  вниз. UI списка слоёв показывает **верхние первыми** (как сейчас список фигур, `ShapeListTest`).
- `MoveLayerCommand(from,to)`, `MoveShapeToLayerCommand(...)`, `ReorderShapesCommand(+layerId)`
  фиксируют `from`/`to` + `layerId`, undo/redo симметричны. Перенос между слоями + ordering
  внутри целевого — **одна** команда, чтобы `Undo` одним шагом вернул и членство, и позицию
  (риск `new.md` §8 «обратимость перемещения между слоями + порядок undo»).
- `OnOrderChanged` + новые сигналы (§7.4); `m_foreignBoundsDirty=true` после любого изменения
  слоя; `PruneInvalidSelection` после `Undo/Redo` и после операций над слоями.

### 5.7 Взаимодействие с `DeleteShapesCommand`, `GroupShapesCommand`, `ReorderShapesCommand`
- `DeleteShapesCommand` (`parentGroupId`+`index`) → добавить `layerId` в `RemovedNode`/
  `CollapsedGroup`; top-level удаляется из своего слоя и восстанавливается в **тот же слой**;
  авто-распад <2 работает внутри слоя; top-level распад восстанавливается в слое. **Слой
  никогда не исчезает** из-за удаления фигур (только `DeleteLayerCommand` удаляет слой).
- `GroupShapesCommand`/`UngroupShapeCommand` — `layerId`, вставка группы в тот же слой.
- `ReorderShapesCommand` — `layerId` для top-level; reorder внутри группы без изменений.
- `MoveShapesCommand`/`ResizeShapesCommand`/`RotateShapesCommand`/`ChangeColorCommand` —
  работают по **id** (`FindShapeById` обходит слои); **любые** фигуры, независимо от слоя;
  `CaptureShapeStates/ApplyShapeStates` без изменений. При `locked`/`!visible` контроллер не
  должен инициировать; сами команды — defensive.
- `MoveShapeToLayerCommand` **отдельно** от reorder; не смешивать с `ReorderShapesCommand`.

---

## 6. Hit-test, выделение, snapping, `ForeignBounds`, canvas (to-be)

Базовые `gfx::Rect` и `editor::SelectionFrame`/`SnapEngine` **не меняются**; меняется **что
подаётся на вход**.

### 6.1 Что попадает в hit-test
- `Picture::FindShapeAt/FindDeepestShapeAt`: пропускать слои `!visible`. Порядок слоёв сверху
  вниз. (+locked-фильтр для редактирования, §5.3, на уровне `EditorController`.)
- `EditorController::OnPointerPressed`, `HitTestSelectedHandle`, `HitTestSelectionFrame`,
  `ForeignBounds`, `MoveShapeToIndex`-UI (`OnListRowMoved`, `LocateShape`): учитывать слой
  (`layerId`); выделять только видимые (+не-locked) фигуры; `m_selectedIds` очищается от
  фигур в скрытых/удалённых слоях (`PruneInvalidSelection`).

### 6.2 `ForeignBounds` + `SnapEngine`
- Сейчас `ForeignBounds()` — top-level невыбранные. **to-be:** **+ только `visible` слои**
  (`new.md` §8 «snap к видимым»); **пропускать выбранные**; сохранить «только top-level».
- Скрытый слой → не snap-цель. После `SetLayerVisible`, `MoveShapeToLayer`, `MoveLayer`,
  `DeleteLayer`, `Undo/Redo`, смены выделения → `m_foreignBoundsDirty=true`.
- `m_foreignBoundsCache` не меняется структурно.

### 6.3 Ограничение холста / min size
`ConstrainToCanvas`, `editor::minShapeSize`, `m_canvasSize`, `SelectionFrame::ApplyHandle`
**без изменений**; слой не вводит своих границ; `AddShape` по-прежнему `ConstrainToCanvas`.
`CancelGesture`, `ApplyShapeStates`, `m_foreignBoundsDirty` сохраняются.

### 6.4 Список фигур
`ShapeListRow` (+`layerId`, см. §9.2); `OnListRow*`/`LocateShape`/`OnListRowMoved` —
reorder внутри **одного** контекста (слой/группа); см. §9.2. Reordering фигур **не** двигает
слой.

---

## 7. Undo/Redo: новые команды и взаимодействие (to-be)

`editor::ICommand`, `editor::UndoHistory`, контроллерный `try/catch`, `m_lastError` —
**без изменений**. Все новые команды — в `Editor/Commands/Commands.{h,cpp}` (`editor`),
никаких обходов `UndoHistory`. Одно действие = одна команда. **`UndoHistory::Execute`
вызывать после успешного `command->Execute()`.**

### 7.1 Новые `ICommand` (имена по образцу существующих `*Command`; `change-impact.md`/`new.md`)

| Команда | Execute | Unexecute (снимок) |
|---|---|---|
| `AddLayerCommand` | создать пустой `Layer` (`id`,`name`; по умолчанию `"layer-N"`,`"Слой N"`); сделать active; (`Picture::AddLayer`) | удалить созданный слой; восстановить `activeLayerId`; (слой пустой; снимок на случай) |
| `DeleteLayerCommand` | снять слой `id` + его фигуры (`Picture::TakeLayer`); корректно поправить active | вставить `Layer::Clone`-снимок на `index`; восстановить active; **нельзя** удалить последний |
| `RenameLayerCommand` | `Layer::SetName(new)` | `SetName(old)` |
| `SetLayerVisibleCommand` | `SetVisible(new)`; чистить выделение скрытого слоя; `m_foreignBoundsDirty` | `SetVisible(old)` |
| `SetLayerLockedCommand` | `SetLocked(new)`; снять выделение фигур locked-слоя | `SetLocked(old)` (рекомендуемое, §5.3) |
| `MoveLayerCommand` | `Picture::MoveLayer(id,to)` | `MoveLayer(id,from)` |
| `MoveShapeToLayerCommand` | перенос id(ов) в `toLayer` (+`toIndex`); запомнить `fromLayer`+`fromIndex`(+родитель); `Picture::MoveShapeToLayer` | вернуть в `fromLayer`+`fromIndex`; симметричный redo; одна команда на всю операцию (§5.6) |

`SetActiveLayer` — **не** `ICommand` (§5.5), как текущее `m_selectedIds`.
`AddShapeCommand` — **расширяем**: запомнить `layerId` активного слоя; Undo `DeleteShape`,
Redo вставить в **тот же** `layerId`. Существующие команды — §5.7.

### 7.2 Что каждая команда меняет и восстанавливает
- Слой: `id`, `name`, `visible`, (`locked`), `index`, `activeLayerId`, `m_layers` size/order.
- Фигуры: членство `layerId`, `index`, порядок; целостность `m_shapeSubscriptions`
  (`TakeLayer`/`InsertLayer`/`MoveShapeToLayer` пере-строят подписки; объекты фигур не клонируем
  лишний раз — двигаем `unique_ptr`; для `DeleteLayerCommand` снимок — `Layer::Clone`).
- Выделение не часть команды; после `Undo/Redo` `EditorController::PruneInvalidSelection`
  + `m_foreignBoundsDirty`. (`new.md` предлагает «явное восстановление выделения» — можно как
  улучшение, но текущий код просто чистит.)

### 7.3 Как сейчас команды ходят в `Picture` (чтобы поток не сломался)
`m_document.TakeShape`, `InsertShape`, `InsertShapeIntoLayer`, `FindShapeById`, `FindParentGroup`,
`GetShapeIndex`, `GetShapes`, `GetShapesCount`, `MoveShapeToIndex`, `ContainsShape`, `Clear`,
`ReplaceWith`, `AddShape`. Слои добавляют параллельные `Layer`-API (§3.3). `GroupShape`-API
(`TakeChild/InsertChild/AddChild/TakeChildren/MoveChildToIndex`) не меняется.

### 7.4 Сигналы `Picture`
Существующие `OnShapeAdded/Removed/Moved/ColorChanged/GeometryChanged`, `OnOrderChanged` —
**сохранить**; `MoveShapeToLayer` эмитит `OnOrderChanged` (+`OnLayerChanged`, не `Removed/Added`
парой, если фигура не удаляется реально). **Добавить (to-be, Boost.Signals2):**
`OnLayerAdded`, `OnLayerRemoved`, `OnLayerChanged` (name/visible/locked), `OnLayerOrderChanged`,
`OnActiveLayerChanged`. (Текущий immediate-mode рендер перечитывает документ каждый кадр;
сигналы нужны наблюдателям/`OnOrderChanged`, см. `ObserverTest`.) Не менять существующие сигнатуры.

---

## 8. Рендеринг (to-be)

- `gfx::ICanvas`, `gfx::CanvasSvg`, `gfx::NullCanvas`, `gfx::SfmlCanvas`, `gfx::Color`, `gfx::Rect`,
  `PushRotation/PopRotation` — **без изменений** (`new.md` §8 «ничего принципиально»).
- `Picture::DrawPicture(canvas)` → **итерация по `m_layers` по порядку, пропуск `!visible`**,
  внутри слоя — `shape->Draw(canvas)` в порядке `Layer::m_shapes`; группы как сейчас
  (`ShapeDrawingVisitor`). `m_activeLayerId` **не** влияет на render.
- `EditorView::DrawCanvas` (`frontend_sfml`) — без изменений (вызывает `DrawPicture`).
- `CanvasSvg` (`core`) выводит тот же порядок; **опционально** оборачивать каждый видимый слой
  в `<g>` (с `id`/`name`) — **не требуется**; если делать, это расширение `CanvasSvg`, не
  `gfx::ICanvas`. `NullCanvas` — без изменений.
- Рекомендация для UI (не модель): индикатор активного слоя + «глазок» видимости + (locked)
  в списке слоёв; скрытые не рисуем.

---

## 9. Фронтенд: `EditorController`, `UiCommand`, `EditorWindow`, `EditorView`, `EditorLayout`, `EditorSession` (to-be)

### 9.1 `editor::EditorController`
Новые методы (через команды §7; `m_lastError` паттерн; `CancelGesture`; `m_foreignBoundsDirty`;
`PruneInvalidSelection`):
- `CreateLayer(name?)`, `DeleteLayer(layerId)`, `RenameLayer(layerId,name)`,
  `SetLayerVisible(layerId,bool)`, `SetLayerLocked(layerId,bool)`,
  `MoveLayer(layerId,toIndex)` (+`MoveLayerUp/Down`), `MoveShapesToLayer(ids,targetLayerId)`
  (+`MoveSelectedToLayer(targetLayerId)`), `SetActiveLayer(layerId)`.
- Геттеры для view: `GetLayers()`, `GetLayerCount()`, `GetActiveLayerId()`, `GetLayer(...)`,
  `IsLayerVisible(...)`, `IsLayerLocked(...)`, **`GetLayerListRows()`** (+слой для UI).
- `editor::UiCommand` (`Editor/Controller/EditorTypes.h`, `editor`) **+ новые без-payload**
  значения (симметрично существующим): `AddLayer`, `DeleteLayer`, `RenameLayer`,
  `ToggleLayerVisible`, `ToggleLayerLocked`, `MoveShapeToLayer`, `MoveLayerUp`, `MoveLayerDown`,
  `SetActiveLayer`. **Цель-слой** передаётся отдельным сигналом/аргументом (см. §9.3), а **не**
  зашивается в `UiCommand`, т.к. `UiCommand` без нагрузки (как `OnListRowPressed(row)` отдельно
  от `UiCommand`, и `ChangeColor` отдельным методом). Существующие значения **не** меняем.
- `AddShape(...)` → создавать в **активном** слое. `NewDocument` → один пустой слой + active +
  `m_history.Clear()`. `LoadDocument/SaveDocument` → новый сериализатор (§10, `DocumentSerializer`).
- `m_foreignBoundsDirty` инвалидировать во всех новых мутациях; `PruneInvalidSelection`.
- **`GetShapeListRows`** — `ShapeListRow +layerId` (§9.2); учёт `visible/locked`/active-слоя.

### 9.2 `editor::ShapeListRow` + `editor::layout`
- `ShapeListRow { id; parentId; depth; group; +std::string layerId; }`. Список фигур —
  (a) только **активный слой**, или (b) сгруппировано по слоям. **Рекомендация:** (a) для
  минимального UI + отдельный список слоёв; `OnListRow*`/`LocateShape` работают в пределах
  слоя. (Зафиксировать §10.8.)
- `editor::layout` (`Editor/View/EditorLayout.{h,cpp}`, **`editor`**, без SFML):
  добавить геометрию панели слоёв, не ломая `ShapeList*`:
  `LayerListBounds`, `LayerListRowsBounds`, `LayerListRowBounds(row,scroll)`,
  `HitTestLayerList`, `VisibilityToggleBounds`, `LockToggleBounds`, `ActiveIndicatorBounds`,
  `RenameButtonBounds`, константы `layerRowHeight`, `layerListHeight`, `layerListScrollbarWidth`;
  `AddLayerButton`, `DeleteLayerButton`. Панель можно разделить: **сверху «Слои»**, **ниже
  «Фигуры»**; пересмотреть `shapeListWidth`/`CanvasBounds` (учитывает `shapeListWidth`).
  Существующие `ShapeListBounds/RowsBounds/RowBounds/HitTestShapeList` сохранить для фигур.
- Заголовок панели: «Слои» → для списка слоёв; список фигур → «Фигуры». (Сейчас `DrawShapeList`
  label `"Слои"`.)

### 9.3 `editor::EditorWindow` (`frontend_sfml`) — новые сигналы + hit-test
Существующие `OnCommand`, `OnListRow*`, `OnListScrolled`, `OnCancel`, `OnPointer*`, `OnCanvasResized`,
`OnPromptAccepted/Cancelled`, `OnOpen/SaveFileRequested`(через контроллер) — сохранить. **+**
- `OnLayerRowPressed(index,toggle)`, `OnLayerActivated(index)`, `OnLayerVisibilityToggled(index)`,
  `OnLayerLockToggled(index)`, `OnLayerRowMoved(from,to)`, `OnLayerRowReleased`,
  `OnLayerRenameRequested(index)`, `OnAddLayerRequested`, `OnDeleteLayerRequested`.
- **Текстовый ввод имени слоя:** переиспользовать паттерн `editor::FilePrompt`
  (`AppendCodepoint/EraseLastCharacter`, `FilePromptView`) либо лёгкий `TextPrompt`;
  **не** перегружать `FilePromptMode{Open,Save}` — либо отдельный режим/диалог. Цель-слой для
  `MoveShapeToLayer` — выбор целевого слоя в UI (drop на строку слоя / меню), затем
  `EditorController::MoveShapesToLayer`. `EditorSession::ConnectSignals` прокидывает новые
  сигналы. `EditorWindow` остаётся **view/input**, без мутации модели. (`new.md` §8 «drag в
  списке слоёв; переключатель видимости».)

### 9.4 `editor::EditorView` (`frontend_sfml`, только чтение)
- `DrawShapeList` → разделить на **`DrawLayerList`** (слои + visibility/locked + active +
  имя + reorder-handle) и **`DrawShapeList`** (фигуры, +`layerId`); **рисовать только видимое**
  (рендер уже скипает `!visible`; в списке скрытые слои помечаем, но фигуры скрытых не
  показываем как выбираемые). Кнопки add/delete layer. Без мутации. `editor::layout` даёт геометрию.

### 9.5 `editor::EditorSession` / `editor::EditorApp`
`EditorSession::ConnectSignals` + прокинуть новые сигналы `EditorWindow`→`EditorController`;
`EditorApp` без изменений; `UiCommand::NewDocument/OpenDocument` перехват как сейчас.
`Picture`/`NullCanvas` без изменений.

---

## 10. Persistence: `shapes v3 → v4` (`Picture/model/DocumentSerializer.*`, `core`)

Сейчас `DocumentSerializer::Save(vector<unique_ptr<IShape>>,…)`, `Load→vector<unique_ptr<IShape>>`,
`fileVersion=3`, `ShapeSavingVisitor`, `groupedVersion=2`, `rotatedVersion=3`. `LoadDocument`
→`Picture::ReplaceWith`, `SaveDocument`→`SaveToFile(m_document.GetShapes(),…)`.

### 10.1 Новый API (совместимо)
- **Основной:** `Save(const shapes::Picture&, ostream)`, `SaveToFile(const shapes::Picture&, path)`,
  `LoadDocument(istream)→shapes::Document`, `LoadDocumentFromFile(path)→shapes::Document`;
  `shapes::Document` (`core`, новый, напр. `Picture/model/Document.{h}`) = `vector<unique_ptr<Layer>>
  layers;` (+`activeLayerId`? — рекомендуется **не** сериализовать, §5.5).
- **Совместимость:** оставить `Save(const vector<unique_ptr<IShape>>&,…)`, `SaveToFile(…)`,
  `Load(istream)→vector<unique_ptr<IShape>>`(сплющить все слои; документировать), `LoadFromFile`;
  `Picture::ReplaceWith(vector<unique_ptr<IShape>>)`. Обёртывание в один слой `"layer-1"`.
  (`DocumentTests` используют `Load`/`Save` с сырым вектором — см. §1.9.)
- `Picture::ReplaceWith(shapes::Document/…)` / `Picture::SetLayers(vector<unique_ptr<Layer>>)`;
  `EditorController::LoadDocument`→`ReplaceWith`, `SaveDocument`→`Save(picture,…)`; `NewDocument`→`Clear`.

### 10.2 Формат v4 (text; back-compat)
- Header `shapes 4`; `fileVersion=4`; принимать `version >= firstVersion(1) && <= 4`.
- `layer <id> <visible 0|1> <locked 0|1> <name…rest-of-line>` … `endlayer`. Внутри —
  **неизменённые** `shape …`/`group … end` (v3). Имя слоя с пробелами: `Split` режет по
  пробелам → брать **остаток строки** после заголовка (или escaping/`std::quoted`); пустое →
  дефолт. `\r`-strip, комментарии `#`, отступы как сейчас. `endlayer` ≠ `end` (группы).
- **Обратное чтение v1–v3:** нет `layer`-строк → все фигуры в **один неявный** слой
  `"layer-1"`, `visible=true`, `locked=false`, `name` дефолт. (`new.md` §8.) Глобальная
  уникальность id фигур сохраняется **по всем слоям**. v1/v2/v3 читаются как сейчас.
- **Save всегда v4**, все слои в порядке `m_layers`, `ShapeSavingVisitor` для фигур; **active
  layer не сериализуется**; **глобальная уникальность id** проверяется; `DocumentError` на
  ошибках. **Пустой документ** = один пустой `layer`, без фигур. **Неизвестная команда**,
  незакрытый `group`/`endlayer`, дубль id → `DocumentError`. (`DocumentTests`.)

### 10.3 Миграция `Picture::m_shapes → Layer`
- Разовая внутренняя миграция; публичные shape-методы сохраняются (§3.3); команды/view/тесты
  обновляются (§11.3); **файловая миграция** старых `.shapes` — через back-compat чтения (§10.2).
- Существующие тесты, читающие/пишущие `m_document.GetShapes()`, `SaveToText(picture.GetShapes())`,
  `SaveToFile(picture.GetShapes(),…)`, перевести на `Save(picture,…)`/`FlattenedShapes()`/`Layer::GetShapes()`.

---

## 11. Влияние на компоненты, вызовы и тесты

### 11.1 Карта компонентов (C3, как в `editor-architecture.md`, +слои)

| Компонент | as-is | to-be (слои) | Граница |
|---|---|---|---|
| **Document** `shapes::Picture` | `m_shapes`, v-фигуры | `m_layers`, `m_activeLayerId`, `Layer` API, слои-сигналы; render/filter по `visible` | `core` |
| **Shape model** | `IShape/Shape/GroupShape`, `ShapeFactory`, visitor | **без изменений**; группы внутри слоя | `core` |
| **`shapes::Layer`** (new) | — | контейнер владения + `visible/locked/name/id`, `Clone` | `core` |
| **EditorController** | команды, выделение, hit-test, `ForeignBounds`, `ShapeListRow` | + layer-методы, `UiCommand`, `layerId`, filter `visible/locked`, invalidate | `editor` |
| **Commands** | `ICommand`, `*Command`, `UndoHistory`, `ShapeState` | + 7 layer-команд, `layerId` в delete/reorder/group/add | `editor` |
| **UndoHistory / ICommand** | — | **без изменений** | `editor` |
| **EditorGeometry** | `SelectionFrame`,`SnapEngine`,`GuideLine`,`ResizeHandle` | **без изменений**; входные `others` фильтруются | `editor` |
| **EditorLayout** | `ShapeList*`,`CanvasBounds` | + геометрия панели слоёв; без SFML | `editor` |
| **Input `EditorWindow`** | `OnCommand`,`OnListRow*`,prompt | + layer-сигналы, hit-test слоёв, rename-input | `frontend_sfml` |
| **View `EditorView`** | `DrawCanvas`,`DrawShapeList`,… | + `DrawLayerList`, read-only | `frontend_sfml` |
| **Rendering** | `gfx::ICanvas`,`CanvasSvg`,`NullCanvas`,`SfmlCanvas` | **без изменений**; `DrawPicture` по слоям, skip `!visible` | `core`/`frontend_sfml` |
| **Persistence** | `DocumentSerializer`,`ShapeSavingVisitor`,v3 | `shapes v4`, `Layer`, back-compat v1–v3, `shapes::Document` | `core` |
| **App/FilePrompt** | `EditorSession`,`EditorApp`,`FilePrompt`,`main` | + прокидка layer-сигналов; rename-промпт | `frontend_sfml`/`editor` |

### 11.2 CMake
- `add_library(core … Picture/model/Layer/Layer.h .cpp …)` (+`Picture/model/Document.*`, если
  выделять `shapes::Document`); остальное в существующих `core/editor/frontend_sfml`. Новые
  команды — в `editor` (`Commands.cpp`). **Новая библиотека не нужна.** `task4_tests` +
  `Tests/LayerTests.cpp`, `Tests/LayerCommandsTests.cpp`, `Tests/LayerDocumentTests.cpp`
  (зарегистрировать в `add_executable(task4_tests …)`).

### 11.3 Что мигрирует (call-site inventory, to-be)
Внутри `core`:
- `Picture::{AddShape,InsertShape,TakeShape,DeleteShape,Clear,ReplaceWith,MoveShapeToIndex,
  GetShapes,GetShapesCount,GetShapeIndex,FindShapeIndex,FindShapeAt,FindDeepestShapeAt,
  FindShapeById,FindParentGroup,FindTopLevelOwner,FindTopLevelShape,MovePicture,DrawPicture,
  m_shapeSubscriptions,SubscribeToShapeEvents,Picture(copy)}` — перевести на `m_layers`.
- `DocumentSerializer::{Save,SaveToFile,Load,LoadFromFile}` + `ShapeSavingVisitor` + parser —
  работать со слоями; `fileVersion=3→4`.
В `editor`:
- `Commands.cpp`: `AddShapeCommand`, `DeleteShapesCommand`, `GroupShapesCommand`,
  `UngroupShapeCommand`, `ReorderShapesCommand`, `ChangeColorCommand` (итерирует `GetShapes()`),
  `CaptureShapeStates`; `GroupShapesCommand` `InsertShape(count,…)`.
- `EditorController.cpp`: `AddShape`, `GetShapeListRows`, `ForeignBounds`, `GroupSelected`
  (`GetShapeIndex…`), `OnListRowMoved`, `LocateShape`, `SaveDocument`, `LoadDocument`,
  `NewDocument`, `m_document.GetShapes()`.
- `editor::layout`.
В `frontend_sfml`:
- `EditorView::{DrawCanvas,DrawShapeList,…}`, `EditorWindow::{OnListRow…,IsInShapeList,
  HitTestShapeListRow…}` + новые, `EditorSession::ConnectSignals`.
В `Tests/` (не ломать; адаптировать механически):
- `DocumentTests`, `ShapeListTest`, `GroupTests`, `UndoRedoTests`, `MultiSelectionTest`,
  `RotationTests`, `SnapTest`, `EditorControllerTest`, `FilePromptTest`, `ObserverTest`,
  `EditorLayoutTest`, `ShapeTests`. Особенно `picture.GetShapes()`, `GetShapes().back/front`,
  `SaveToText(picture.GetShapes())`, `SaveToFile(picture.GetShapes(),…)`, `GetShapeIndex`,
  `GetShapesCount`, `Picture::ReplaceWith`.
- Зелёные инварианты (`AGENTS.md`, §1.9) **сохранять**; при одном слое поведение идентично.

### 11.4 Как проверять (из `AGENTS.md`)
Сборка + тесты: `cmake --build cmake-build-debug` и `ctest --test-dir cmake-build-debug
--output-on-failure` (target `task4_tests`). Обязательно зелёными: `Tests/UndoRedoTests`,
`GroupTests`, `MultiSelectionTest`, `RotationTests`, `ObserverTest`, `DocumentTests`,
`EditorControllerTest`, `ShapeListTest`, `SnapTest`, `EditorLayoutTest`, `FilePromptTest`,
`ShapeTests`. (`new.md` §10.) Новые тесты — §12.

---

## 12. Тесты (to-be)

Не менять существующие утверждения без необходимости; добавить:

**`Tests/LayerTests.cpp` (core `Picture`/`Layer`):**
- новый документ: один пустой слой, active; `m_layers.size()>=1`; нельзя удалить последний.
- `AddShape` → в активный слой; `AddShapeToLayer`; фигура ровно в одном слое; глобальная
  уникальность id; `FindShapeById`/`FindParentGroup`/`FindTopLevelOwner` по всем слоям.
- `MoveShapeToLayer`: членство + позиция; сохранение подписок (`ObserverTest`-style
  `OnShapeMoved` после переноса); `OnOrderChanged`/`OnLayerChanged`.
- render-order: `DrawPicture` снизу вверх по слоям; **`!visible` пропускается**; ordering
  внутри слоя; `CanvasSvg`-вывод. (`NullCanvas`.)
- hit-test: скрытый слой не попадает (`FindShapeAt/FindDeepestShapeAt`); порядок слоёв сверху
  вниз.
- `Clear`/`ReplaceWith`/copy-ctor `Picture` со слоями; `Layer::Clone` глубоко (включая группы).

**`Tests/LayerCommandsTests.cpp` (editor Undo/Redo):**
- `AddLayerCommand`, `DeleteLayerCommand` (snapshot+index+active restore; последний слой не
  удаляется; содержимое восстанавливается включая вложенные группы), `RenameLayerCommand`,
  `SetLayerVisibleCommand`, `SetLayerLockedCommand`, `MoveLayerCommand`,
  `MoveShapeToLayerCommand` (from/to + индексы; Undo/Redo; одна команда; §5.6).
- **взаимодействие:** `AddShapeCommand` в active-слое (+remember `layerId`); `DeleteShapesCommand`
  в слое (+`layerId`, распад <2 внутри слоя); `GroupShapesCommand`/`UngroupShapeCommand`
  (+`layerId`, тот же слой); `ReorderShapesCommand` (+`layerId`); `Undo/Redo` →
  `PruneInvalidSelection` + `m_foreignBoundsDirty`.
- `SetLayerVisible(false)` → фигуры слоя сняты с выделения; snap/`ForeignBounds` исключают
  скрытый; hit-test исключает скрытый/locked.
- `UndoHistory` порядок: каскады + комбинации layer-команд (как `new.md` §6 для удаления).

**`Tests/LayerDocumentTests.cpp` (persistence):**
- round-trip **v4**: слои, имена (с пробелами!), visible, locked, порядок, фигуры, группы,
  active **не** сериализуется; пустой документ; глобальный id.
- **back-compat v1/v2/v3** → один неявный `"layer-1"`; текущие `DocumentTests` v1/v2/v3 зелёные.
- ошибки: дубль id, незакрытый `endlayer`, неизвестная команда, неверная версия; неудачная
  загрузка не разрушает состояние (`DocumentTests`).

**`EditorLayoutTest`/`EditorControllerTest`/`ShapeListTest`-style:** геометрия панели слоёв;
`OnLayer*`; rename; active; `GetLayerListRows`; reordering слоёв UI; `ShapeListRow.layerId`.
**`SnapTest`/`EditorControllerTest`:** `ForeignBounds` фильтр `visible`.

---

## 13. Открытые вопросы и риски (зафиксировать перед/во время реализации)

Из `new.md` §8 «Риски» + конкретизация. Рекомендация в скобках.

1. **Модель владения.** (§3.2) `m_shapes→m_layers` с владением в `Layer` **vs** `Picture`
   владеет всем + `layerId`. [recommended: владение в `Layer`; `Picture`-фасад §3.3.]
2. **`IShape::layerId`?** [нет; принадлежность по владению + `Picture::LocateShape`, §3.4.]
3. **Active layer.** Где хранить, undo-able? [ `Picture::m_activeLayerId`; не сериализовать;
   не отдельная команда; восстанавливается `Add/DeleteLayerCommand`, §5.5.]
4. **`visible` vs `locked`.** [минимум `visible`; `locked` рекомендуется отдельной фазой; оси
   ортогональны; snap-политика к locked — зафиксировать.]
5. **Delete layer semantic.** [удалить со слоем, обратимо; нельзя последний; §5.1; альтернатива
   merge-into-neighbor — отклонена.]
6. **Move to layer.** [только верхнеуровневые; цель + позиция; snapshot from/to + index; §5.4.]
7. **Grouping across layers.** [только один слой; `GroupShapesCommand` `layerId`; §5.2/5.5.]
8. **Shape list scope.** [активный слой vs сгруппировано по всем; §9.2.]
9. **`GetShapes()` back-compat.** [сплющенный read-only вид vs `unique_ptr&`; §3.3; обновить
   тесты §11.3.]
10. **`GetShapesCount()` scope.** [сумма top-level по всем слоям; §3.3.]
11. **`OnOrderChanged` + layer-сигналы.** [сохранить; добавить `OnLayer*`, §7.4; invalidate.]
12. **Serialization name escaping + active.** [rest-of-line/escaping; active не сохраняем; §10.2.]
13. **`ReorderShapesCommand` + `LocateShape`.** [same-parent + same-layer; §6.4.]
14. **`ForeignBounds` scope.** [top-level + visible + не выбранные; +locked-политика; §6.2.]
15. **Canvas constraints.** [`ConstrainToCanvas`/`minShapeSize` не меняются; §6.3.]
16. **Group ≥2 invariant.** [как сейчас только в `DeleteShapesCommand`; слой не влияет; §5.7.]
17. **`m_foreignBoundsDirty`, `PruneInvalidSelection`, `CancelGesture`.** [инвалидация после
    layer-ops и undo/redo; §7.2.]
18. **UI surface.** [panel split, buttons, rename, drag reorder; `editor::layout`; §9.]
19. **Multi-window.** [`EditorSession` per window; `Picture` per session; без shared layers; §9.5.]

**Отложено (явно не в scope этого плана):** per-layer opacity/blend, per-layer canvas bounds,
locked как обязательная фича, reordering фигур между слоями через drag на холсте, per-layer
undo stacks, `<g>` в SVG, смена `gfx::ICanvas`, перенос вложенных детей между слоями отдельно.

---

## 14. Фазы реализации (каждая — отдельным PR, после ревью этого плана; **код здесь не пишется**)

**Фаза 0 — модель `Layer` + миграция `Picture` (core).** `shapes::Layer`, `m_layers`,
`m_activeLayerId`, инварианты §3.2, `Picture`-фасад §3.3, слои-сигналы §7.4, `Layer::Clone`,
copy-ctor, `Clear/ReplaceWith/SetLayers`. Сохранить поведение при одном слое. CMake `core`.
→ `Tests/LayerTests` + зелёные `DocumentTests/ObserverTest/ShapeListTest/GroupTests/…`.
**Фаза 1 — render + hit-test + snap.** `DrawPicture` по слоям skip `!visible`; `FindShapeAt*`
filter; `ForeignBounds` filter; §8. → `SnapTest`, `EditorControllerTest`.
**Фаза 2 — команды + Undo/Redo.** §7; `layerId` в `Delete/Group/Ungroup/Reorder/Add`; §5.7;
`PruneInvalidSelection`; invalidate. → `Tests/LayerCommandsTests`, `UndoRedoTests`, `GroupTests`.
**Фаза 3 — контроллер + `UiCommand`.** §9.1; `EditorController` layer-методы; active; selection
rules §5.5; `GetLayerListRows`, `ShapeListRow.layerId`. → `EditorControllerTest`, `ShapeListTest`.
**Фаза 4 — persistence v4.** §10; `shapes::Document`, `Layer` serialize, back-compat v1–v3,
`ReplaceWith`, `Load/SaveDocument`. → `Tests/LayerDocumentTests`, `DocumentTests`, `FilePromptTest`.
**Фаза 5 — фронтенд.** `editor::layout` panel §9.2; `EditorWindow` signals/hit-test §9.3;
`EditorView::DrawLayerList` §9.4; rename-prompt; `EditorSession`. → `EditorLayoutTest`, build.
**Фаза 6 — тесты + docs.** §12; обновить `AGENTS.md`/`editor-architecture.md`
(+`change-impact.md`) снимок as-is (после реализации); `CMakeLists`. Полный `ctest`.

---

## 15. Краткое резюме

- Слой = **ортогональный контейнер** `shapes::Layer` в `core`, владеющий верхнеуровневыми
  фигурами; `Picture::m_shapes → m_layers`; группы `GroupShape` — **внутри** слоя; фигурная
  модель и `gfx::ICanvas` **не меняются**.
- Z-order двухосевой: **между слоями** (`m_layers`, `MoveLayerCommand`) + **внутри**
  (`MoveShapeToIndex`/`ReorderShapesCommand`, как сейчас); render снизу вверх, skip `!visible`;
  hit-test/snap/`ForeignBounds` фильтруют `visible` (+`locked`); активный слой принимает новые
  фигуры.
- Все операции над слоями — **`ICommand`+`UndoHistory`**; новые `AddLayerCommand`,
  `DeleteLayerCommand`, `RenameLayerCommand`, `SetLayerVisibleCommand`, `SetLayerLockedCommand`,
  `MoveLayerCommand`, `MoveShapeToLayerCommand`; существующие команды получают `layerId`;
  снимки для `Undo` (`Layer::Clone`, `from/to`,`index`,`activeLayerId`); `PruneInvalidSelection`,
  `m_foreignBoundsDirty`.
- Persistence `shapes v3→v4`: `layer … endlayer`, `visible`, `locked`, `name`, порядок;
  back-compat чтение v1–v3 как один слой; `shapes::Document`; `Picture::ReplaceWith`/`SetLayers`.
- Фронтенд читает модель read-only: `editor::layout` + панель слоёв; `EditorWindow`-сигналы;
  `UiCommand::*Layer`; `EditorView::DrawLayerList`; `EditorSession` wiring; границы
  `core/editor/frontend_sfml` сохранены; `editor`/`CMakeLists` — точечно.
- Тесты: сохранить зелёные; добавить `LayerTests`, `LayerCommandsTests`, `LayerDocumentTests`;
  проверять `UndoRedoTests/GroupTests/MultiSelectionTest/RotationTests/ObserverTest/
  DocumentTests/EditorControllerTest/ShapeListTest/SnapTest/EditorLayoutTest/FilePromptTest`.
- При одном слое поведение **идентично** текущему; миграция `m_shapes→m_layers` —
  внутренняя + механическое обновление вызовов/тестов (§11.3) + file back-compat (§10).
