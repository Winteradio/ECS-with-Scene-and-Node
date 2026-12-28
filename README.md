# ECS

A C++ entity component system (ECS) library that groups the data each system needs into a Node.

| | |
|---|---|
| **Period** | 2023 – 2026 |
| **Tech** | C++17, CMake |
| **Result** | A `LightNode` and a `RenderNode` on the same Entity share one `Transform` without copying it. |
| **Details** | [Portfolio page](https://winteradio.github.io/en/ecs.html) |

## Design

- **Entity** records a unique identifier (UUID) and the types of its Components and Nodes so code can check membership without fetching the data.
- **Registry** keeps one `Container<T, Base>` per type. Each container uses the Entity UUID as its key so the same ID finds related objects across types.
- **Node** holds an `ObjectPtr` handle for each Component a system needs. Wiring these handles at creation lets systems read and update the same data.
- **Graph** uses Kahn's algorithm to order work by dependency. It starts with items that have no prerequisites and adds each remaining item once all its prerequisites are ready.

## Example

```cpp
#include <Memory/include/Memory.h>
#include <Object/Entity.h>
#include <Object/Data.h>
#include <Container/Registry.h>

struct Transform : ECS::Component
{
	GENERATE(Transform);
public :
	float x = 0.f;
};

struct LightNode : ECS::Node
{
	GENERATE(LightNode);
public :
	PROPERTY(transform);
	Memory::ObjectPtr<Transform> transform;
};

struct RenderNode : ECS::Node
{
	GENERATE(RenderNode);
public :
	PROPERTY(transform);
	Memory::ObjectPtr<Transform> transform;
};

int main()
{
	Memory::Init(1024 * 1024, 1);

	ECS::Entity entity("Lamp");
	ECS::Registry<ECS::Component> components;
	ECS::Registry<ECS::Node> nodes;

	auto transform = components.Create<Transform>(entity.GetID());
	auto light = nodes.Create<LightNode>(entity.GetID());
	auto render = nodes.Create<RenderNode>(entity.GetID());

	light->transform = transform;
	render->transform = transform;

	entity.AddComponent<Transform>();
	entity.AddNode<LightNode>();
	entity.AddNode<RenderNode>();

	transform->x = 2.f; // Both Nodes see the new position.
}
```

## Build

Tested on Windows with MSVC in Release mode. Requires CMake 3.20 or later.

```powershell
git clone --recursive https://github.com/Winteradio/ECS-with-Scene-and-Node.git
cd ECS-with-Scene-and-Node
cmake -S . -B build
cmake --build build --config Release
./build/Release/Demo.exe
```

The default build includes the demo and a shared library. Add `-DLIBRARY_TYPE=STATIC` to the configure command for a static library.

## Limits

- ECS stores `ObjectPtr` handles. In the default shared build on Windows, [MemoryPool](https://github.com/Winteradio/MemoryPool) can reclaim live objects during `Memory::Collect()`. Build with `-DLIBRARY_TYPE=STATIC` to use garbage collection.
- Creating a Node does not fill its Component handles. Assign each one explicitly.
- On a dependency cycle, `GetSorted()` logs the cycle and returns an empty list.

## Related

[Game-Engine](https://github.com/Winteradio/Game-Engine) provides `World`, `TypedSystem`, and `Optional` and uses the graph to order render passes.

ECS uses [MemoryPool](https://github.com/Winteradio/MemoryPool) for object handles, [Reflection](https://github.com/Winteradio/Reflection) for type information, [Container](https://github.com/Winteradio/Container) for storage, [Log](https://github.com/Winteradio/Log) for diagnostics, and [CMake](https://github.com/Winteradio/CMake) for build settings.

## License

MIT
