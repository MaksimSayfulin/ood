# AGENTS.md - архитектурный контекст для AI-агента


## 1. Назначение проекта

Desktop приложение графический редактор, один процесс,
одно окно на сессию, может быть несколько окон. Пользователь:

- рисует прямоугольники / эллипсы / треугольники
- выделяет одну / несколько фигур, включая вложенные в группы,
- перемещает, меняет размер, поворачивает, меняет цвет, удаляет,
- группирует / разгруппирует, меняет порядок слоёв (z-order),
- использует привязку (snapping) к краям/центрам + направляющие,
- ограничение холста, минимальный размер,
- отмена/повтор (Undo/Redo) обратимых операций,
- сохранение/загрузка документа,

## 2. Структура проекта 

| Компонент        | Ключевые классы                                                                                                                                            | Файлы                                                                 | CMake                     |
|------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------|-----------------------------------------------------------------------|---------------------------|
| App              | `EditorApp`, `EditorSession`, `main`                                                                                                                       | `main.cpp`, `Editor/App/*`                                            | `task4`, `frontend_sfml`  |
| Input            | `EditorWindow`                                                                                                                                             | `Editor/Input/EditorWindow.*`                                         | `frontend_sfml`           |
| View             | `EditorView`                                                                                                                                               | `Editor/View/EditorView.*`                                            | `frontend_sfml`           |
| EditorLayout     | `editor::layout`                                                                                                                                           | `Editor/View/EditorLayout.*`                                          | `editor`                  |
| Rendering        | `gfx::ICanvas`, `CanvasSvg`, `NullCanvas`, `SfmlCanvas`, `Color`, `Rect`, `ToSfmlColor`                                                                    | `Graphics/*`, `Picture/view/SfmlCanvas.*`, `Picture/view/SfmlColor.*` | `core` (+`frontend_sfml`) |
| FilePrompt       | `FilePrompt`, `FilePromptView`, `FilePromptMode`                                                                                                           | `Editor/File/*`, `Editor/Controller/EditorTypes.h`                    | `editor`                  |
| EditorController | `EditorController`, `EditorTypes`, `Tool/UiCommand/ResizeHandle`                                                                                           | `Editor/Controller/*`                                                 | `editor`                  |
| Commands         | `ICommand`, `*Command`, `UndoHistory`, `ShapeState`                                                                                                        | `Editor/Commands/*`                                                   | `editor`                  |
| EditorGeometry   | `SelectionFrame`, `SnapEngine`, `GuideLine`, `ResizeHandle`                                                                                                | `Editor/Geometry/*`                                                   | `editor`                  |
| Document         | `shapes::Picture`                                                                                                                                          | `Picture/model/Picture.*`                                             | `core`                    |
| Shape model      | `IShape`, `Shape`, `GroupShape`, `IShapeGeometry`, `Rectangle/Ellipse/Triangle/Line`, `ShapeFactory`, `IShapeVisitor`, `ShapeDrawingVisitor`, `gfx::Color` | `Shape/*`, `Graphics/Color/*`                                         | `core`                    |
| Document         | `DocumentSerializer`, `DocumentError`                                                                                                                      | `Picture/model/DocumentSerializer.*`                                  | `core`                    |

Внешние: SFML 3, Boost.Signals2, файловая система. Тесты: `Tests/`.


## 3. Для AI-агента: как работать

- Не редактировать исходный код, если явно не попросили. По умолчанию -
  анализ / план / ревью. 
- Сопоставлять с реальным кодом. Не выдумывать классы/методы/файлы/сигналы.
  Отделять as-is от to-be; не выдавать нереализованное как существующее. 
- Ссылаться на код (`Editor/...`, `Picture/...`, `Shape/...`, `Graphics/...`,
  `CMakeLists.txt`, `Tests/...`). 
- Сохранять архитектурные границы: не ломать `core`/`editor`/
  `frontend_sfml`, не обходить `ICommand/UndoHistory`, не смешивать View и Model
- Проверять тестами (`Tests/UndoRedoTests`, `GroupTests`, `MultiSelectionTest`,
  `RotationTests`, `ObserverTest`, `DocumentTests`, `EditorControllerTest`, ...).
  План - без кода. 

