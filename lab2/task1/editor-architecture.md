# C3 — Component Diagram: графический редактор

| Компонент        | Ключевые классы | Файлы | CMake |
|------------------|---|---|---|
| App              | `EditorApp`, `EditorSession`, `main` | `main.cpp`, `Editor/App/*` | `task4`, `frontend_sfml` |
| Input            | `EditorWindow` | `Editor/Input/EditorWindow.*` | `frontend_sfml` |
| View             | `EditorView` | `Editor/View/EditorView.*` | `frontend_sfml` |
| EditorLayout     | `editor::layout` | `Editor/View/EditorLayout.*` | `editor` |
| Rendering        | `gfx::ICanvas`, `CanvasSvg`, `NullCanvas`, `SfmlCanvas`, `Color`, `Rect`, `ToSfmlColor` | `Graphics/*`, `Picture/view/SfmlCanvas.*`, `Picture/view/SfmlColor.*` | `core` (+`frontend_sfml`) |
| FilePrompt       | `FilePrompt`, `FilePromptView`, `FilePromptMode` | `Editor/File/*`, `Editor/Controller/EditorTypes.h` | `editor` |
| EditorController | `EditorController`, `EditorTypes`, `Tool/UiCommand/ResizeHandle` | `Editor/Controller/*` | `editor` |
| Commands         | `ICommand`, `*Command`, `UndoHistory`, `ShapeState` | `Editor/Commands/*` | `editor` |
| EditorGeometry   | `SelectionFrame`, `SnapEngine`, `GuideLine`, `ResizeHandle` | `Editor/Geometry/*` | `editor` |
| Document         | `shapes::Picture` | `Picture/model/Picture.*` | `core` |
| Shape model      | `IShape`, `Shape`, `GroupShape`, `IShapeGeometry`, `Rectangle/Ellipse/Triangle/Line`, `ShapeFactory`, `IShapeVisitor`, `ShapeDrawingVisitor`, `gfx::Color` | `Shape/*`, `Graphics/Color/*` | `core` |
| Document         | `DocumentSerializer`, `DocumentError` | `Picture/model/DocumentSerializer.*` | `core` |
