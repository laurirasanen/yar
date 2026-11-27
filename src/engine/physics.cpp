#include "physics.h"

#include "../public/engine/iphysics.h"
#include "../public/time_util.h"
#include "../public/util.h"
#include "box3d/box3d.h"
#include "box3d/id.h"

#include <thread>

namespace yar
{
constexpr std::shared_ptr<PhysicsBody> InternalBody(std::shared_ptr<IPhysicsBody>& body)
{
    const auto b = dynamic_pointer_cast<PhysicsBody>(body);
    if (b == nullptr)
    {
        throw std::runtime_error("Invalid type for physics body");
    }
    return b;
}

constexpr b3BodyType BodyTypeToB3(PhysicsBodyType t)
{
    switch (t)
    {
        case PhysicsBodyType::BODY_STATIC:
        {
            return b3_staticBody;
        }

        case PhysicsBodyType::BODY_KINEMATIC:
        {
            return b3_kinematicBody;
        }

        case PhysicsBodyType::BODY_DYNAMIC:
        {
            return b3_dynamicBody;
        }

        default:
        {
            throw std::runtime_error(std::format("Unhandled body type {}", static_cast<int>(t)));
        }
    }
}

constexpr b3Pos GlmToB3(const glm::vec3& v)
{
    return {v.x, v.y, v.z};
}

constexpr b3Quat GlmToB3(const glm::quat& q)
{
    return {
        .v = {q.x, q.y, q.z},
        .s = q.w
    };
}

constexpr glm::vec3 B3ToGlm(const b3Pos& v)
{
    return {v.x, v.y, v.z};
}

constexpr glm::quat B3ToGlm(const b3Quat& q)
{
    glm::quat g = {};

    g.x = q.v.x;
    g.y = q.v.y;
    g.z = q.v.z;
    g.w = q.s;

    return g;
}

Physics::Physics() : m_stats({})
{
    auto worldDef    = b3DefaultWorldDef();
    worldDef.gravity = {0, -9.81f, 0};

    uint32_t cores       = std::thread::hardware_concurrency() / 2;
    cores                = CLAMP(cores, 1, 8);
    worldDef.workerCount = cores;

    // Initial capacity to avoid allocs at runtime.
    // TODO: adjust
    worldDef.capacity.contactCount      = 256;
    worldDef.capacity.dynamicBodyCount  = 32;
    worldDef.capacity.dynamicShapeCount = 32;
    worldDef.capacity.staticBodyCount   = 128;
    worldDef.capacity.staticShapeCount  = 128;

    m_worldId = b3CreateWorld(&worldDef);
}

Physics::~Physics()
{
    b3DestroyWorld(m_worldId);
}

void Physics::Step(float deltaTime)
{
    const auto startTime    = Time::Now();
    const int  subStepCount = 4;

    b3World_Step(m_worldId, deltaTime, subStepCount);

    const auto counters = b3World_GetCounters(m_worldId);

    std::scoped_lock lock {m_statsMutex};
    m_stats.MemoryBytes      = static_cast<size_t>(counters.byteCount);
    m_stats.Bodies           = static_cast<uint32_t>(counters.bodyCount);
    m_stats.Shapes           = static_cast<uint32_t>(counters.shapeCount);
    m_stats.Contacts         = static_cast<uint32_t>(counters.contactCount);
    m_stats.ContactsAwake    = static_cast<uint32_t>(counters.awakeContactCount);
    m_stats.ContactsRecycled = static_cast<uint32_t>(counters.recycledContactCount);
    m_stats.Joints           = static_cast<uint32_t>(counters.jointCount);
    m_stats.Islands          = static_cast<uint32_t>(counters.islandCount);
    m_stats.Tasks            = static_cast<uint32_t>(counters.taskCount);
    m_stats.UpdateTime       = Time::Now() - startTime;
}

void Physics::AddShape(
    std::shared_ptr<IPhysicsBody> body,
    PhysicsShapeType              type,
    const glm::vec3&              position,
    const glm::quat&              rotation,
    const glm::vec3&              extent
)
{
    const auto b      = InternalBody(body);
    const auto bodyId = b->GetBodyID();

    b3ShapeDef shapeDef = b3DefaultShapeDef();
    b3ShapeId  shapeId  = {};

    switch (type)
    {
        case PhysicsShapeType::SHAPE_BOX:
        {
            b3Transform transform = {};
            transform.p           = GlmToB3(position);
            transform.q           = GlmToB3(rotation);
            b3BoxHull hull = b3MakeTransformedBoxHull(extent.x, extent.y, extent.z, transform);
            shapeId        = b3CreateHullShape(bodyId, &shapeDef, &hull.base);
            break;
        }

        case PhysicsShapeType::SHAPE_SPHERE:
        {
            const auto longestAxis = MAX(MAX(extent.x, extent.y), extent.z);
            b3Sphere   sphere      = {.center = GlmToB3(position), .radius = longestAxis};
            shapeDef.baseMaterial.rollingResistance = 0.05f;
            shapeId = b3CreateSphereShape(bodyId, &shapeDef, &sphere);
            break;
        }

        case PhysicsShapeType::SHAPE_CAPSULE:
        {
            const auto radius      = MAX(extent.x, extent.z);
            const auto offset      = MAX(0.0f, extent.y - radius);
            const auto localCenter = rotation * glm::vec3 {0, offset, 0};
            const auto center1     = GlmToB3(position + localCenter);
            const auto center2     = GlmToB3(position - localCenter);
            b3Capsule  capsule     = {.center1 = center1, .center2 = center2, .radius = radius};
            shapeDef.baseMaterial.rollingResistance = 0.2f;
            shapeId = b3CreateCapsuleShape(bodyId, &shapeDef, &capsule);
            break;
        }

        default:
        {
            throw std::runtime_error(
                std::format("Unhandled physics shape type {}", static_cast<int>(type))
            );
        }
    }

    auto shape = PhysicsShape(shapeId);
    b->AddShape(shape);
}

std::shared_ptr<IPhysicsBody> Physics::CreateBody(
    PhysicsBodyType  type,
    const glm::vec3& position,
    const glm::quat& rotation
)
{
    b3BodyDef bodyDef      = b3DefaultBodyDef();
    bodyDef.type           = BodyTypeToB3(type);
    bodyDef.position       = GlmToB3(position);
    bodyDef.rotation       = GlmToB3(rotation);
    bodyDef.linearDamping  = 0.0f;
    bodyDef.angularDamping = 0.1f;
    bodyDef.isEnabled      = false;
    b3BodyId bodyId        = b3CreateBody(m_worldId, &bodyDef);

    return std::make_shared<PhysicsBody>(bodyId);
}

void Physics::DestroyBody(std::shared_ptr<IPhysicsBody> body)
{
    const auto b = InternalBody(body);
    for (const auto& shape : b->GetShapes())
    {
        b3DestroyShape(shape.GetShape(), false);
    }
    b3DestroyBody(b->GetBodyID());
}

void Physics::EnableBody(std::shared_ptr<IPhysicsBody> body)
{
    const auto b = InternalBody(body);
    b3Body_Enable(b->GetBodyID());
}

void Physics::DisableBody(std::shared_ptr<IPhysicsBody> body)
{
    const auto b = InternalBody(body);
    b3Body_Disable(b->GetBodyID());
}

Transform Physics::GetTransform(std::shared_ptr<IPhysicsBody> body)
{
    const auto b   = InternalBody(body);
    const auto b3t = b3Body_GetTransform(b->GetBodyID());
    auto       t   = Transform();
    t.SetPosition(B3ToGlm(b3t.p));
    t.SetRotation(B3ToGlm(b3t.q));
    return t;
}

void Physics::SetTransform(std::shared_ptr<IPhysicsBody> body, const Transform& t)
{
    const auto b = InternalBody(body);
    b3Body_SetTransform(b->GetBodyID(), GlmToB3(t.GetPosition()), GlmToB3(t.GetRotation()));
}

glm::vec3 Physics::GetLinearVelocity(std::shared_ptr<IPhysicsBody> body)
{
    const auto b   = InternalBody(body);
    const auto b3v = b3Body_GetLinearVelocity(b->GetBodyID());
    return B3ToGlm(b3v);
}

void Physics::SetLinearVelocity(std::shared_ptr<IPhysicsBody> body, const glm::vec3 v)
{
    const auto b = InternalBody(body);
    b3Body_SetLinearVelocity(b->GetBodyID(), GlmToB3(v));
}

glm::vec3 Physics::GetAngularVelocity(std::shared_ptr<IPhysicsBody> body)
{
    const auto b   = InternalBody(body);
    const auto b3v = b3Body_GetAngularVelocity(b->GetBodyID());
    return B3ToGlm(b3v);
}

void Physics::SetAngularVelocity(std::shared_ptr<IPhysicsBody> body, const glm::vec3 v)
{
    const auto b = InternalBody(body);
    b3Body_SetAngularVelocity(b->GetBodyID(), GlmToB3(v));
}

void Physics::SetLinearDamping(std::shared_ptr<IPhysicsBody> body, float d)
{
    const auto b = InternalBody(body);
    b3Body_SetLinearDamping(b->GetBodyID(), d);
}

void Physics::SetAngularDamping(std::shared_ptr<IPhysicsBody> body, float d)
{
    const auto b = InternalBody(body);
    b3Body_SetAngularDamping(b->GetBodyID(), d);
}
}; // namespace yar
