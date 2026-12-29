# ECS

A C++ entity component system (ECS) library that groups the data each system needs into a Node.

| | |
|---|---|
| **Period** | 2023 – 2026 |
| **Tech** | C++17, CMake |
| **Result** | A `LightNode` and a `RenderNode` on the same Entity share one `Transform` without copying it. |
| **Details** | [Portfolio page](https://winteradio.github.io/en/ecs.html) |

## Design

### Entity

- Holds a unique identifier (UUID) and a name
- Records the types of its Components and Nodes, so membership is checked without fetching the data

### Registry

- Keeps one `Container<T, Base>` per type
- Every container uses the Entity UUID as its key, so one ID finds the related objects of all types

### Node

- Holds an `ObjectPtr` for each Component that a system needs
- Several Nodes can point to the same Component, so systems share the data without copying it

### Graph

- Orders work by dependency with Kahn's algorithm
- Starts from the items without prerequisites and adds each item once all of its prerequisites are ready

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

- Requires CMake 3.20 or later
- Tested on Windows (MSVC) and Linux (GCC 13, Clang 18)
- The first configure downloads googletest

```sh
git clone https://github.com/Winteradio/ECS-with-Scene-and-Node.git
cd ECS-with-Scene-and-Node
git submodule update --init
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

Do not use `--recursive`. The build only uses the submodules at the top level.

The tests are in `demofile` and build as `Demo`.

| Option | Effect |
|---|---|
| `-DCMAKE_BUILD_TYPE=Release` | Release build on Linux |
| `-DECS_DEMO_FILE=OFF` | Skip the tests and the googletest download |
| `-DLIBRARY_TYPE=STATIC` | Build a static library (default: `SHARED`) |

## Limits

- A `Registry` is not a root. Keep it in an object that a `RootPtr` reaches, or `Memory::Collect()` reclaims its Components and Nodes
- Creating a Node does not fill its Component handles, so assign each one explicitly
- On a dependency cycle, `GetSorted()` logs the cycle and returns an empty list

## Related

| Repository | Relation |
|---|---|
| [Game-Engine](https://github.com/Winteradio/Game-Engine) | Provides `World`, `TypedSystem`, and `Optional`, and orders render passes with the graph |
| [MemoryPool](https://github.com/Winteradio/MemoryPool) | Object handles |
| [Reflection](https://github.com/Winteradio/Reflection) | Type information |
| [Container](https://github.com/Winteradio/Container) | Storage |
| [Log](https://github.com/Winteradio/Log) | Diagnostics |
| [CMake](https://github.com/Winteradio/CMake) | Build setup |

## License

MIT
