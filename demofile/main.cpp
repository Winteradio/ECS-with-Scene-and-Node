#include <Log/include/Log.h>
#include <Log/include/LogPlatform.h>

#include <Memory/include/Memory.h>

#include <Object/Object.h>
#include <Object/Entity.h>
#include <Object/Data.h>
#include <Container/Registry.h>
#include <Container/Container.h>
#include <Graph/Graph.h>
#include <UUID/UUID.h>

#include "ComponentList.h"
#include "NodeList.h"

// Note: <ECS.h> itself is not includable right now - it pulls in "Container/DataRegistry.h"
// and "Container/SystemRegistry.h", neither of which exists anywhere in include/, and it
// declares no fallback. ECS::TypedSystem / ECS::NodeRegistry / ECS::ComponentRegistry /
// ECS::SystemRegistry don't exist either. That's exactly why issue #8 ("the demo isn't
// build") happened - the old demo (and <ECS.h> itself) never actually compiled. This demo
// includes only the headers that actually exist and are used below: ECS::Object / ECS::Entity /
// ECS::Component / ECS::Node / ECS::Registry<Base> / ECS::Graph<Base, BaseNode> / ECS::GraphNode<T>.

static bool s_failed = false;

static void Fail(const char* message)
{
	LOGERROR() << "[Error] " << message;
	s_failed = true;
}

void EntityBasicTest()
{
	LOGINFO() << "========== Entity Basic Test Start ==========";

	// 1. Construction, UUID uniqueness, name
	{
		LOGINFO() << "[Test 1] Construction & UUID Uniqueness";

		ECS::Entity a("Player");
		ECS::Entity b("Enemy");

		LOGINFO() << "a.GetName() : " << a.GetName() << ", a.GetID() : " << a.GetID().ToString();
		LOGINFO() << "b.GetName() : " << b.GetName() << ", b.GetID() : " << b.GetID().ToString();

		if (a.GetName() == "Player" && b.GetName() == "Enemy" && a.GetID() != b.GetID())
		{
			LOGINFO() << "Construction & UUID Uniqueness Passed";
		}
		else
		{
			Fail("Construction & UUID Uniqueness");
		}
	}

	// 2. AddComponent / HasComponent / RemoveComponent
	{
		LOGINFO() << "[Test 2] Component Registration";

		ECS::Entity entity("Player");
		entity.AddComponent<MeshComponent>();
		entity.AddComponent<VelocityComponent>();

		LOGINFO() << "HasComponent<MeshComponent>() : " << (entity.HasComponent<MeshComponent>() ? "true" : "false");
		LOGINFO() << "HasComponent<TransformComponent>() (not added) : " << (entity.HasComponent<TransformComponent>() ? "true" : "false");

		entity.RemoveComponent<MeshComponent>();
		LOGINFO() << "After RemoveComponent<MeshComponent>() : " << (entity.HasComponent<MeshComponent>() ? "true" : "false");

		if (!entity.HasComponent<MeshComponent>() && entity.HasComponent<VelocityComponent>())
		{
			LOGINFO() << "Component Registration Passed";
		}
		else
		{
			Fail("Component Registration");
		}
	}

	// 3. AddNode / HasNode / RemoveNode - regression test for #12
	// (Entity::AddNode<T>() used to register into m_componentType instead of m_nodeType)
	{
		LOGINFO() << "[Test 3] Node Registration (regression check for #12)";

		ECS::Entity entity("Player");
		entity.AddNode<CameraNode>();

		const bool registeredAsNode = entity.HasNode<CameraNode>();

		// HasComponent<CameraNode>() can't be called here at all - CameraNode derives ECS::Node,
		// not ECS::Component, so HasComponent<T>()'s own static_assert(Utils::IsComponent<T>, ...)
		// fails to compile for it regardless of #12. To check for cross-contamination we have to
		// go around that compile-time constraint and inspect the raw component-type set directly.
		const bool leakedIntoComponent = entity.GetComponentType().Contains(Reflection::TypeInfo::Get<CameraNode>());

		LOGINFO() << "HasNode<CameraNode>() : " << (registeredAsNode ? "true" : "false");
		LOGINFO() << "CameraNode's TypeInfo found in the component set (must stay false) : " << (leakedIntoComponent ? "true" : "false");

		entity.RemoveNode<CameraNode>();
		LOGINFO() << "After RemoveNode<CameraNode>() : " << (entity.HasNode<CameraNode>() ? "true" : "false");

		if (registeredAsNode && !leakedIntoComponent && !entity.HasNode<CameraNode>())
		{
			LOGINFO() << "Node Registration Passed - #12 stays fixed";
		}
		else
		{
			Fail("AddNode<T>() is registering into the wrong set again");
		}
	}

	// 4. Move construction / assignment - regression test for #13
	// (Entity's move assignment used to copy the base and self-move m_name, so nothing actually moved)
	{
		LOGINFO() << "[Test 4] Move Semantics (regression check for #13)";

		ECS::Entity source("Original");
		const ECS::UUID sourceID = source.GetID();

		ECS::Entity moved = std::move(source);
		LOGINFO() << "moved.GetName() : " << moved.GetName() << ", moved.GetID() == source's original ID : " << (moved.GetID() == sourceID ? "true" : "false");

		ECS::Entity assigned("Placeholder");
		assigned = std::move(moved);
		LOGINFO() << "assigned.GetName() (expect Original) : " << assigned.GetName();

		if (assigned.GetName() == "Original" && assigned.GetID() == sourceID)
		{
			LOGINFO() << "Move Semantics Passed - #13 stays fixed";
		}
		else
		{
			Fail("Move assignment is not actually moving the name/id again");
		}
	}

	LOGINFO() << "========== Entity Basic Test End ==========";
}

void RegistryTest()
{
	LOGINFO() << "========== Registry Test Start ==========";

	// Only components with no hand-written constructor of their own (MeshComponent /
	// VelocityComponent / TransformComponent) are compatible with Registry<Base>::Create() -
	// it forwards Args... straight into MakePtr<T>(Args...) and never re-injects the id into
	// T's constructor, so a type like ResourceComponent(const UUID&, const std::string&) can't
	// be built through this path today. Sticking to the default-constructible ones here.
	{
		LOGINFO() << "[Test 1] Create / Get / Remove";

		ECS::Registry<ECS::Component> registry;

		ECS::UUID meshID;
		ECS::UUID velocityID;

		Memory::ObjectPtr<MeshComponent> mesh = registry.Create<MeshComponent>(meshID);
		Memory::ObjectPtr<VelocityComponent> velocity = registry.Create<VelocityComponent>(velocityID);

		LOGINFO() << "Create<MeshComponent> : " << (mesh ? "ok" : "failed");
		LOGINFO() << "Create<VelocityComponent> : " << (velocity ? "ok" : "failed");

		Memory::ObjectPtr<ECS::BaseContainer<ECS::Component>> container = registry.GetContainer(Reflection::TypeInfo::Get<MeshComponent>());
		LOGINFO() << "GetContainer(MeshComponent's TypeInfo) : " << (container ? "found" : "missing");

		registry.Remove<MeshComponent>(meshID);
		Memory::ObjectPtr<ECS::BaseContainer<ECS::Component>> afterRemove = registry.GetContainer(Reflection::TypeInfo::Get<MeshComponent>());
		Memory::ObjectPtr<MeshComponent> refetched = afterRemove ? Memory::Cast<ECS::Container<MeshComponent, ECS::Component>>(afterRemove)->Get(meshID) : Memory::ObjectPtr<MeshComponent>();

		LOGINFO() << "Mesh still findable after Remove<MeshComponent>(meshID) : " << (refetched ? "true (unexpected)" : "false (expected)");

		if (mesh && velocity && container && !refetched)
		{
			LOGINFO() << "Create / Get / Remove Passed";
		}
		else
		{
			Fail("Create / Get / Remove");
		}
	}

	// 2. Clear
	{
		LOGINFO() << "[Test 2] Clear";

		ECS::Registry<ECS::Component> registry;

		ECS::UUID id;
		registry.Create<TransformComponent>(id);

		registry.Clear();

		Memory::ObjectPtr<ECS::BaseContainer<ECS::Component>> container = registry.GetContainer(Reflection::TypeInfo::Get<TransformComponent>());
		LOGINFO() << "GetContainer after Clear() : " << (container ? "still present (unexpected)" : "gone (expected)");
		if (container)
		{
			Fail("The container is still present after Clear()");
		}
	}

	LOGINFO() << "========== Registry Test End ==========";
}

void GraphBasicTest()
{
	LOGINFO() << "========== Graph Basic Test Start ==========";

	// 1. Create / GetSorted with no dependencies
	{
		LOGINFO() << "[Test 1] Create & GetSorted (no dependencies)";

		ECS::Graph<ECS::Entity> graph;

		graph.Create<ECS::Entity>("A");
		graph.Create<ECS::Entity>("B");
		graph.Create<ECS::Entity>("C");

		const auto& sorted = graph.GetSorted();
		LOGINFO() << "Sorted count (expect 3) : " << sorted.Size();
		if (sorted.Size() != 3)
		{
			Fail("GetSorted() lost an independent node");
		}

		for (const auto& entity : sorted)
		{
			LOGINFO() << "  " << entity->GetName();
		}
	}

	// 2. Add - wrapping an externally-owned RefPtr instead of creating a fresh one
	{
		LOGINFO() << "[Test 2] Add (externally-created entity)";

		ECS::Graph<ECS::Entity> graph;

		Memory::RefPtr<ECS::Entity> standalone = Memory::MakeRef<ECS::Entity>("Standalone");
		graph.Add(standalone);

		Memory::RefPtr<ECS::Entity> fetched = graph.Get(standalone->GetID());
		LOGINFO() << "Get() after Add() : " << (fetched && fetched->GetID() == standalone->GetID() ? "found" : "missing");
		if (!fetched || fetched->GetID() != standalone->GetID())
		{
			Fail("Get() cannot find the added entity");
		}
	}

	// 3. GetNode - hit and miss. Miss is a regression check for #15
	// (GetNode<T>() used to return a reference to a shared function-local static on a miss,
	// so mutating one miss result used to poison every other miss for the same T).
	{
		LOGINFO() << "[Test 3] GetNode Hit/Miss (regression check for #15)";

		ECS::Graph<ECS::Entity> graph;
		Memory::RefPtr<ECS::Entity> entity = graph.Create<ECS::Entity>("Known");

		auto hit = graph.GetNode(entity->GetID());
		LOGINFO() << "GetNode(known id) : " << (hit ? "found" : "missing");

		ECS::UUID missingIDFirst;
		ECS::UUID missingIDSecond;

		auto missFirst = graph.GetNode(missingIDFirst);
		auto missSecond = graph.GetNode(missingIDSecond);

		LOGINFO() << "GetNode(missing id #1) : " << (missFirst ? "found (unexpected)" : "empty (expected)");
		LOGINFO() << "GetNode(missing id #2) : " << (missSecond ? "found (unexpected)" : "empty (expected)");

		if (hit && !missFirst && !missSecond)
		{
			LOGINFO() << "GetNode Hit/Miss Passed - #15 stays fixed";
		}
		else
		{
			Fail("GetNode is returning something on a miss again");
		}
	}

	// 4. Remove - dependency cleanup on every remaining node
	{
		LOGINFO() << "[Test 4] Remove & Dependency Cleanup";

		ECS::Graph<ECS::Entity> graph;

		Memory::RefPtr<ECS::Entity> a = graph.Create<ECS::Entity>("A");
		Memory::RefPtr<ECS::Entity> b = graph.Create<ECS::Entity>("B");

		auto nodeA = graph.GetNode(a->GetID());
		auto nodeB = graph.GetNode(b->GetID());
		nodeB->SetDependency(nodeA); // B depends on A

		LOGINFO() << "B's dependency count before Remove(A) : " << nodeB->GetDependData().Size();

		graph.Remove(a->GetID());

		LOGINFO() << "B's dependency count after Remove(A) (expect 0) : " << nodeB->GetDependData().Size();

		if (nodeB->GetDependData().Size() == 0)
		{
			LOGINFO() << "Remove & Dependency Cleanup Passed";
		}
		else
		{
			Fail("Remove & Dependency Cleanup");
		}
	}

	LOGINFO() << "========== Graph Basic Test End ==========";
}

// Shared helper: a sorted order is valid only if every dependency appears strictly
// before the node that depends on it.
bool VerifyTopologicalOrder(ECS::Graph<ECS::Entity>& graph, const wtr::DynamicArray<Memory::RefPtr<ECS::Entity>>& sorted)
{
	wtr::HashMap<ECS::UUID, size_t> position;
	for (size_t index = 0; index < sorted.Size(); index++)
	{
		position[sorted[index]->GetID()] = index;
	}

	for (size_t index = 0; index < sorted.Size(); index++)
	{
		auto node = graph.GetNode(sorted[index]->GetID());
		if (!node)
		{
			continue;
		}

		for (const auto& dependID : node->GetDependData())
		{
			auto itr = position.Find(dependID);
			if (itr == position.End())
			{
				continue;
			}

			if (itr->second >= index)
			{
				return false;
			}
		}
	}

	return true;
}

void GraphDependencyTest()
{
	LOGINFO() << "========== Graph Dependency Test Start ==========";

	// Build the same diamond-shaped dependency graph the old System demo used:
	//
	// Gravity   Camera
	//    |        |
	// Collision   |
	//    |        |
	//   Move     /
	//     \     /
	//      Render
	{
		LOGINFO() << "[Test 1] Diamond DAG - Topological Order";

		ECS::Graph<ECS::Entity> graph;

		Memory::RefPtr<ECS::Entity> gravity = graph.Create<ECS::Entity>("Gravity");
		Memory::RefPtr<ECS::Entity> camera = graph.Create<ECS::Entity>("Camera");
		Memory::RefPtr<ECS::Entity> collision = graph.Create<ECS::Entity>("Collision");
		Memory::RefPtr<ECS::Entity> move = graph.Create<ECS::Entity>("Move");
		Memory::RefPtr<ECS::Entity> render = graph.Create<ECS::Entity>("Render");

		graph.GetNode(collision->GetID())->SetDependency(graph.GetNode(gravity->GetID()));
		graph.GetNode(move->GetID())->SetDependency(graph.GetNode(collision->GetID()));
		graph.GetNode(render->GetID())->SetDependency(graph.GetNode(move->GetID()));
		graph.GetNode(render->GetID())->SetDependency(graph.GetNode(camera->GetID()));

		const auto& sorted = graph.GetSorted();

		LOGINFO() << "Sorted order :";
		for (const auto& entity : sorted)
		{
			LOGINFO() << "  " << entity->GetName();
		}

		if (sorted.Size() == 5 && VerifyTopologicalOrder(graph, sorted))
		{
			LOGINFO() << "Diamond DAG Passed - every dependency precedes its dependent";
		}
		else
		{
			Fail("Sorted order violates a dependency");
		}
	}

	LOGINFO() << "========== Graph Dependency Test End ==========";
}

void GraphCircularTest()
{
	LOGINFO() << "========== Graph Circular Test Start ==========";

	{
		LOGINFO() << "[Test 1] Circular Dependency Detection & Recovery";

		ECS::Graph<ECS::Entity> graph;

		Memory::RefPtr<ECS::Entity> move = graph.Create<ECS::Entity>("Move");
		Memory::RefPtr<ECS::Entity> render = graph.Create<ECS::Entity>("Render");

		graph.GetNode(render->GetID())->SetDependency(graph.GetNode(move->GetID())); // Render depends on Move

		// GetSorted() returns a reference to the graph's own m_sortedNode, not a snapshot copy -
		// every binding below (validSorted/brokenSorted/recoveredSorted) aliases the SAME
		// container across time, so any size/content check must be captured into a plain
		// value immediately, before the next GetSorted() call rebuilds it out from under us.
		const size_t validCount = graph.GetSorted().Size();
		LOGINFO() << "Before introducing the cycle, sorted count : " << validCount;

		// Now make Move depend on Render too - Move -> Render -> Move is a cycle.
		graph.GetNode(move->GetID())->SetDependency(graph.GetNode(render->GetID()));

		const size_t brokenCount = graph.GetSorted().Size();
		LOGINFO() << "With the cycle introduced, sorted count (expect 0) : " << brokenCount;

		// Break the cycle again and confirm the graph recovers.
		graph.GetNode(move->GetID())->RemoveDependency(graph.GetNode(render->GetID()));

		LOGINFO() << "Move's dependency count after RemoveDependency (expect 0) : " << graph.GetNode(move->GetID())->GetDependData().Size();
		LOGINFO() << "Render's dependency count (expect 1, still depends on Move) : " << graph.GetNode(render->GetID())->GetDependData().Size();

		const auto& recoveredSorted = graph.GetSorted();
		const size_t recoveredCount = recoveredSorted.Size();
		LOGINFO() << "After RemoveDependency, sorted count (expect 2) : " << recoveredCount;

		LOGINFO() << "Recovered order :";
		for (const auto& entity : recoveredSorted)
		{
			auto node = graph.GetNode(entity->GetID());
			LOGINFO() << "  " << entity->GetName() << " (depend count : " << (node ? node->GetDependData().Size() : 0) << ")";
		}

		if (brokenCount == 0 && recoveredCount == 2 && VerifyTopologicalOrder(graph, recoveredSorted))
		{
			LOGINFO() << "Circular Dependency Detection & Recovery Passed";
		}
		else
		{
			Fail("Cycle handling or recovery did not behave as expected");
		}
	}

	LOGINFO() << "========== Graph Circular Test End ==========";
}

struct TrackedComponent : public ECS::Component
{
	GENERATE(TrackedComponent);

public :
	TrackedComponent() { s_count++; }
	~TrackedComponent() { s_count--; }

	static inline int s_count = 0;
};

struct RegistryHolder
{
	GENERATE(RegistryHolder);

public :
	PROPERTY(components);
	ECS::Registry<ECS::Component> components;
};

void GarbageCollectionTest()
{
	ECS::Entity entity("Tracked");

	Memory::RootPtr<RegistryHolder> rooted = Memory::MakePtr<RegistryHolder>();
	rooted->components.Create<TrackedComponent>(entity.GetID());

	ECS::Registry<ECS::Component> unrooted;
	unrooted.Create<TrackedComponent>(entity.GetID());

	Memory::Collect();

	if (TrackedComponent::s_count == 1)
	{
		LOGINFO() << "Garbage Collection Passed - only the rooted registry keeps its component";
	}
	else
	{
		Fail("The collector must keep only the component of the rooted registry");
	}
}

int MAIN()
{
	Log::Init(1024, Log::Enum::eMode_Print, Log::Enum::eLevel_Type);

	Memory::Init(1024, 10000);

	EntityBasicTest();
	RegistryTest();
	GraphBasicTest();
	GraphDependencyTest();
	GraphCircularTest();
	GarbageCollectionTest();

	Memory::Collect();
	Memory::Release();

	system("pause");

	return s_failed ? 1 : 0;
}
