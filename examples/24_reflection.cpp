#include <savepoint/savepoint.hpp>

#include <filesystem>
#include <string>
#include <type_traits>
#include <vector>

#include "assert.hpp"

#ifdef SAVEPOINT_REFLECTION
static constexpr SavepointVersion kVersion{0, 0, 0};

struct Vector2
{
    int X;
    int Y;

    bool operator==(const Vector2& other) const
    {
        return X == other.X && Y == other.Y;
    }
};

struct EntityInventory
{
    std::string Owner;
    std::vector<std::string> Items;

    void Visit(SavepointVisitor& visitor)
    {
        visitor(Owner);
        visitor(Items);
    }

    bool operator==(const EntityInventory& other) const
    {
        return Owner == other.Owner && Items == other.Items;
    }
};

static_assert(!SavepointHasFreeVisit<Vector2>);
static_assert(!SavepointHasMemberVisit<Vector2>);
static_assert(SavepointIsReflectable<Vector2>);
static_assert(std::is_trivially_copyable_v<Vector2>);
static_assert(SavepointHasMemberVisit<EntityInventory>);
static_assert(!SavepointIsReflectable<EntityInventory>);

struct Entity : SavepointEntity
{
    Vector2 Position;
    EntityInventory Inventory;

    bool operator==(const Entity& other) const
    {
        return Position == other.Position && Inventory == other.Inventory;
    }
};
#endif

int main()
{
#ifdef SAVEPOINT_REFLECTION
    std::filesystem::remove("savepoint.sqlite3");

    Savepoint savepoint;
    savepoint.Open("savepoint.sqlite3", kVersion);

    Entity inEntity;
    inEntity.Position = {64, 128};
    inEntity.Inventory = {"Entity", {"Sword", "Shield"}};

    savepoint.Write(inEntity, 0);
    savepoint.Read<Entity>([&](Entity& outEntity)
    {
        ASSERT(outEntity == inEntity);
        return true;
    }, 0);

    savepoint.Close();
#endif
    return 0;
}
