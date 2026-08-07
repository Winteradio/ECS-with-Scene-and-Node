# WTR ECS Library

A lightweight Entity-Component-System library for C++17, built on top of `Reflection` (type info, `GENERATE`/`PROPERTY` macros) and `Memory` (garbage-collected `ObjectPtr` + ref-counted `RefPtr`). It provides named, ID-tracked entities, a generic UUID-keyed registry, and a dependency graph with topological sorting.

## 📦 Features

* **Entity / Component / Node** - `ECS::Entity` is a named object that tracks which `Component` (pure data) and `Node` (component-combination marker) types are attached to it, by `Reflection::TypeInfo*`.
* **`Registry<Base>`** - generic, GC-managed store keyed by `UUID`. Creates one internal `Container<T, Base>` per concrete type on first use.
* **`Graph<Base, BaseNode>`** - dependency graph over any `ECS::Object`-derived type. `SetDependency`/`RemoveDependency` plus `GetSorted()` for topological order, with cycle detection.
* **Two pointer models, by design** - `Registry`/`Container`/storage hold `Memory::ObjectPtr<T>` (GC-managed, reclaimed via `Memory::Collect()`). `Graph`/`GraphNode` hold `Memory::RefPtr<T>` (independent, deterministic ref-counting). The two are not interchangeable.

## 🧩 Core Types

| Type | Role | File |
| :--- | :--- | :--- |
| `Object` | Base class; owns a `UUID`. | `include/Object/Object.h` |
| `Entity` | Named `Object`; tracks attached `Component`/`Node` types. | `include/Object/Entity.h` |
| `Component` / `Node` | Marker base structs - derive from these for your own data/filter types. | `include/Object/Data.h` |
| `Registry<Base>` | UUID-keyed store, one `Container<T, Base>` per type. | `include/Container/Registry.h` |
| `Container<T, Base>` / `BaseContainer<Base>` | Per-type storage wrapper. | `include/Container/Container.h` |
| `ObjectStorage<T>` / `DataStorage<T>` | `UUID -> Memory::ObjectPtr<T>` map underneath `Container`. | `include/Container/Storage.h` |
| `Graph<Base, BaseNode>` / `GraphNode<T>` | Dependency graph + topological sort. | `include/Graph/Graph.h` |
| `UUID` | 128-bit random identifier, hashable. | `include/UUID/UUID.h` |

## 🚀 Usage

### Entity + Component/Node

```cpp
#include <Object/Entity.h>

ECS::Entity entity("Player");
entity.AddComponent<TransformComponent>();
entity.AddNode<PhysicsNode>();

if (entity.HasComponent<TransformComponent>()) { /* ... */ }
entity.RemoveComponent<TransformComponent>();
```

### Registry

```cpp
#include <Container/Registry.h>

ECS::Registry<ECS::Component> registry;
ECS::UUID id;

Memory::ObjectPtr<TransformComponent> transform = registry.Create<TransformComponent>(id);
registry.Remove<TransformComponent>(id);
```

> `Registry<Base>::Create<T>(id, args...)` forwards only `args...` into `T`'s constructor and sets the id afterward via `SetID()`. A type whose own constructor requires the id as a parameter isn't compatible with this path.

### Graph

```cpp
#include <Graph/Graph.h>

ECS::Graph<ECS::Entity> graph;

Memory::RefPtr<ECS::Entity> a = graph.Create<ECS::Entity>("A");
Memory::RefPtr<ECS::Entity> b = graph.Create<ECS::Entity>("B");

graph.GetNode(b->GetID())->SetDependency(graph.GetNode(a->GetID())); // B depends on A

for (const auto& entity : graph.GetSorted())
{
    // topologically ordered: A before B
}
```

`GetSorted()` returns an empty list (and logs) if the graph currently contains a cycle - it never throws. `GetNode()` returns an empty `Memory::RefPtr` on a lookup miss rather than any kind of shared/sentinel state.

## 🎬 Demo

`demofile/main.cpp` is a runnable walkthrough of everything above - entity/component/node registration, registry lifecycle, graph dependency ordering, cycle detection and recovery, and interaction with `Memory::Collect()`.

## ⚙️ Requirements

* C++17
* `Reflection` (`TypeInfo`, `GENERATE`/`PROPERTY` macros)
* `Memory` (`ObjectPtr`/`RefPtr`, GC)
* `Container` (`HashMap`, `HashSet`, `DynamicArray`, `StaticArray`)

## 📄 License

This project is open-source and licensed under the MIT License.
