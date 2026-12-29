#include <gtest/gtest.h>

#include <Log/include/Log.h>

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

// <ECS.h> is not includable, it pulls in Container/DataRegistry.h and Container/SystemRegistry.h which do not exist (#8).

class MemoryEnvironment : public ::testing::Environment
{
public :
	void SetUp() override
	{
		Log::Init(1024, Log::Enum::eMode_Print, Log::Enum::eLevel_Type);
		Memory::Init(1024, 10000);
	}

	void TearDown() override
	{
		Memory::Collect();
		Memory::Release();
	}
};

static ::testing::Environment* const s_memoryEnvironment = ::testing::AddGlobalTestEnvironment(new MemoryEnvironment);

TEST(Entity, ConstructionAndUniqueID)
{
	ECS::Entity a("Player");
	ECS::Entity b("Enemy");

	EXPECT_EQ(a.GetName(), "Player");
	EXPECT_EQ(b.GetName(), "Enemy");
	EXPECT_NE(a.GetID().ToString(), b.GetID().ToString());
	EXPECT_TRUE(a.GetID() != b.GetID());
}

TEST(Entity, ComponentRegistration)
{
	ECS::Entity entity("Player");
	entity.AddComponent<MeshComponent>();
	entity.AddComponent<VelocityComponent>();

	EXPECT_TRUE(entity.HasComponent<MeshComponent>());
	EXPECT_FALSE(entity.HasComponent<TransformComponent>());

	entity.RemoveComponent<MeshComponent>();
	EXPECT_FALSE(entity.HasComponent<MeshComponent>());
	EXPECT_TRUE(entity.HasComponent<VelocityComponent>());
}

// Regression test for #12
// (Entity::AddNode<T>() used to register into m_componentType instead of m_nodeType)
TEST(Entity, NodeRegistration)
{
	ECS::Entity entity("Player");
	entity.AddNode<CameraNode>();

	EXPECT_TRUE(entity.HasNode<CameraNode>());

	// HasComponent<CameraNode>() does not compile for a Node, so the component set is inspected directly.
	EXPECT_FALSE(entity.GetComponentType().Contains(Reflection::TypeInfo::Get<CameraNode>()));

	entity.RemoveNode<CameraNode>();
	EXPECT_FALSE(entity.HasNode<CameraNode>());
}

// Regression test for #13
// (Entity's move assignment used to copy the base and self-move m_name, so nothing actually moved)
TEST(Entity, Move)
{
	ECS::Entity source("Original");
	const ECS::UUID sourceID = source.GetID();

	ECS::Entity moved = std::move(source);
	EXPECT_EQ(moved.GetName(), "Original");
	EXPECT_TRUE(moved.GetID() == sourceID);

	ECS::Entity assigned("Placeholder");
	assigned = std::move(moved);
	EXPECT_EQ(assigned.GetName(), "Original");
	EXPECT_TRUE(assigned.GetID() == sourceID);
}

// Registry<Base>::Create() does not pass the id to the constructor, so only default-constructible components are used here.
TEST(Registry, CreateGetRemove)
{
	ECS::Registry<ECS::Component> registry;

	ECS::UUID meshID;
	ECS::UUID velocityID;

	EXPECT_TRUE(registry.Create<MeshComponent>(meshID));
	EXPECT_TRUE(registry.Create<VelocityComponent>(velocityID));

	Memory::ObjectPtr<ECS::BaseContainer<ECS::Component>> container = registry.GetContainer(Reflection::TypeInfo::Get<MeshComponent>());
	ASSERT_TRUE(container);

	Memory::ObjectPtr<ECS::Container<MeshComponent, ECS::Component>> meshContainer = Memory::Cast<ECS::Container<MeshComponent, ECS::Component>>(container);
	ASSERT_TRUE(meshContainer);
	EXPECT_TRUE(meshContainer->Get(meshID));

	registry.Remove<MeshComponent>(meshID);
	meshContainer = registry.GetContainer<MeshComponent>();
	ASSERT_TRUE(meshContainer);
	EXPECT_FALSE(meshContainer->Get(meshID));
}

TEST(Registry, Clear)
{
	ECS::Registry<ECS::Component> registry;

	ECS::UUID id;
	registry.Create<TransformComponent>(id);

	registry.Clear();

	EXPECT_FALSE(registry.GetContainer(Reflection::TypeInfo::Get<TransformComponent>()));
}

TEST(Graph, SortWithoutDependency)
{
	ECS::Graph<ECS::Entity> graph;

	graph.Create<ECS::Entity>("A");
	graph.Create<ECS::Entity>("B");
	graph.Create<ECS::Entity>("C");

	EXPECT_EQ(graph.GetSorted().Size(), 3u);
}

TEST(Graph, Add)
{
	ECS::Graph<ECS::Entity> graph;

	Memory::RefPtr<ECS::Entity> standalone = Memory::MakeRef<ECS::Entity>("Standalone");
	graph.Add(standalone);

	Memory::RefPtr<ECS::Entity> fetched = graph.Get(standalone->GetID());
	ASSERT_TRUE(fetched);
	EXPECT_TRUE(fetched->GetID() == standalone->GetID());
}

// Miss is a regression check for #15
// (GetNode<T>() used to return a reference to a shared function-local static on a miss,
// so mutating one miss result used to poison every other miss for the same T).
TEST(Graph, GetNodeHitAndMiss)
{
	ECS::Graph<ECS::Entity> graph;
	Memory::RefPtr<ECS::Entity> entity = graph.Create<ECS::Entity>("Known");

	EXPECT_TRUE(graph.GetNode(entity->GetID()));

	ECS::UUID missingIDFirst;
	ECS::UUID missingIDSecond;

	EXPECT_FALSE(graph.GetNode(missingIDFirst));
	EXPECT_FALSE(graph.GetNode(missingIDSecond));
}

TEST(Graph, RemoveCleansDependency)
{
	ECS::Graph<ECS::Entity> graph;

	Memory::RefPtr<ECS::Entity> a = graph.Create<ECS::Entity>("A");
	Memory::RefPtr<ECS::Entity> b = graph.Create<ECS::Entity>("B");

	auto nodeA = graph.GetNode(a->GetID());
	auto nodeB = graph.GetNode(b->GetID());
	nodeB->SetDependency(nodeA);
	EXPECT_EQ(nodeB->GetDependData().Size(), 1u);

	graph.Remove(a->GetID());
	EXPECT_EQ(nodeB->GetDependData().Size(), 0u);
}

// Shared helper: a sorted order is valid only if every dependency appears strictly
// before the node that depends on it.
static bool VerifyTopologicalOrder(ECS::Graph<ECS::Entity>& graph, const wtr::DynamicArray<Memory::RefPtr<ECS::Entity>>& sorted)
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

// Build the same diamond-shaped dependency graph the old System demo used:
//
// Gravity   Camera
//    |        |
// Collision   |
//    |        |
//   Move     /
//     \     /
//      Render
TEST(Graph, TopologicalOrder)
{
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
	EXPECT_EQ(sorted.Size(), 5u);
	EXPECT_TRUE(VerifyTopologicalOrder(graph, sorted));
}

TEST(Graph, CircularDependencyAndRecovery)
{
	ECS::Graph<ECS::Entity> graph;

	Memory::RefPtr<ECS::Entity> move = graph.Create<ECS::Entity>("Move");
	Memory::RefPtr<ECS::Entity> render = graph.Create<ECS::Entity>("Render");

	graph.GetNode(render->GetID())->SetDependency(graph.GetNode(move->GetID()));

	// GetSorted() returns a reference to the graph's own m_sortedNode, not a snapshot copy,
	// so the next GetSorted() call rebuilds the container of the previous reference.
	EXPECT_EQ(graph.GetSorted().Size(), 2u);

	graph.GetNode(move->GetID())->SetDependency(graph.GetNode(render->GetID()));
	EXPECT_EQ(graph.GetSorted().Size(), 0u);

	graph.GetNode(move->GetID())->RemoveDependency(graph.GetNode(render->GetID()));
	EXPECT_EQ(graph.GetNode(move->GetID())->GetDependData().Size(), 0u);
	EXPECT_EQ(graph.GetNode(render->GetID())->GetDependData().Size(), 1u);

	const auto& recovered = graph.GetSorted();
	EXPECT_EQ(recovered.Size(), 2u);
	EXPECT_TRUE(VerifyTopologicalOrder(graph, recovered));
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

TEST(GarbageCollector, OnlyRootedRegistryKeepsComponent)
{
	// Drop what the earlier tests left behind.
	Memory::Collect();
	ASSERT_EQ(TrackedComponent::s_count, 0);

	ECS::Entity entity("Tracked");

	Memory::RootPtr<RegistryHolder> rooted = Memory::MakePtr<RegistryHolder>();
	rooted->components.Create<TrackedComponent>(entity.GetID());

	ECS::Registry<ECS::Component> unrooted;
	unrooted.Create<TrackedComponent>(entity.GetID());
	ASSERT_EQ(TrackedComponent::s_count, 2);

	Memory::Collect();
	EXPECT_EQ(TrackedComponent::s_count, 1);
}
