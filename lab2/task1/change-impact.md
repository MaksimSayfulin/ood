# C3 - анализ влияния нового требования

## 1. Приложение: анализ добавления **слоёв** (layers)

Так как описанное вложенное удаление **уже реализовано**, по условию задания
дополнительно приведён анализ **добавления слоёв**. **Это to-be; ничего 
не реализовано**, `shapes::Picture` сейчас **не имеет слоёв**.  

**Что потребуется изучить/изменить:**

| Компонент                | Изменение (to-be)                                                                                                                                                                                          | Причина                               |
|--------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|---------------------------------------|
| **Document (`Picture`)** | новая модель **Layer** + `std::vector<Layer>` вместо/в дополнение к плоского `m_shapes`; порядок слоёв; `m_activeLayer`; видимость `visible`; (`locked`?)                                                  | точка владения фигурами               |
| **Shape model**          | `IShape` без изменений; фигуры принадлежат слою; (`layerId`?)                                                                                                                                              | слой содержит фигуры                  |
| **EditorController**     | `CreateLayer`, `DeleteLayer`, `SetLayerVisible`, `MoveShapeToLayer`, `SetActiveLayer`, `MoveLayer`; выбор видимого/активного; `ForeignBounds` учитывает видимость; `GetShapeListRows` + слой; новые `UiCommand` | управление слоями + обратимые команды |
| **Commands**             | `AddLayerCommand`, `DeleteLayerCommand`, `SetLayerVisibleCommand`, `MoveShapeToLayerCommand`, `MoveLayerCommand`, `RenameLayerCommand`                                                                     | обратимость                           |
| **Input**                | кнопки/меню + `UiCommand::*Layer`; drag в списке слоёв; переключатель видимости; hit-test учитывает видимость/слой                                                                                         | UI                                    |
| **View**                 | `DrawShapeList`/список слоёв; рисовать только `visible`; индикатор активного слоя; не рисовать скрытые                                                                                                     | отображение                           |
| **EditorLayout**         | геометрия панели слоёв                                                                                                                                                                                     | место UI                              |
| **Rendering**            | ничего принципиально; `Picture::DrawPicture` итерирует слои по порядку, пропускает `!visible`; `PushRotation` на фигуры без изменений                                                                      | вывод                                 |
| **EditorGeometry**       | `ForeignBounds`/hit-test только видимые + нужный слой; snap к видимым                                                                                                                                      | привязка/попадание                    |
| **Documents**            | слои, видимость, порядок                                                                                                                                                                                 | формат                                |


**Пользовательский сценарий (to-be).** "Создать слой"->`AddLayerCommand`;
"скрыть слой"->`SetLayerVisibleCommand(false)` (не рисуется, не участвует в
hit-test/snap; не удаляется); "переместить фигуру в слой X"->`MoveShapeToLayerCommand`
(вынуть из текущего списка, вставить в список слоя, запомнить `from`/`to` +
индексы; Undo возвращает; Redo повторяет); "удалить слой"->`DeleteLayerCommand`. 

**Новые взаимодействия.** `EditorController->Picture` (слои); `Commands->Picture`
(слои); `View->Picture` (видимость); `EditorController->EditorView`; `Document<->
Picture`; hit-test/snap фильтрация.

**Риски (to-be).** ортогональность `GroupShape` vs `Layer`; что такое
"удалить слой с фигурами"; активный слой и выбор; видимость vs блокировка;
обратимость перемещения между слоями + порядок
undo; миграция `Picture::m_shapes`->`Layer`, тесты, `ForeignBounds`, сериализация
документа. 
