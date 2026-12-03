#include "../public/ui/iui.h"
#include "ecs/boxmesh.h"
#include "ecs/camera.h"
#include "ecs/entity.h"
#include "ecs/grass.h"
#include "ecs/mesh.h"
#include "ecs/planemesh.h"
#include "ecs/rigidbody.h"
#include "ecs/sky.h"
#include "engine/entry.h"
#include "engine/iapp.h"
#include "engine/iengine.h"
#include "engine/iphysics.h"
#include "log.h"
#include "renderer/irenderer.h"
#include "resource/resource.h"
#include "transform.h"
#include "window/input.h"
#include "window/iwindow.h"
#include "world/iworld.h"

#include <glm/vec3.hpp>

using namespace yar;

class ExampleApp : public IApplication
{
  public:
    int Start() override
    {
        LOG_INFO("Hello from example");

        g_window->SetTitle("example");

        auto cam        = std::make_shared<Entity>("camera");
        m_camera        = cam->AddComponent<NoclipCamera>();
        m_camera->Pitch = 10.0f;
        m_camera->transform.SetPosition({0.10f, 0.15f, -0.8f});

        g_world->AddEntity(cam);

        m_loadingStarted  = false;
        m_loadingFinished = false;

        return 0;
    }

    void Update(float deltaTime) override
    {
        if (!m_loadingFinished)
        {
            return;
        }

        const auto frameInput = g_engine->GetFrameInput();
        if (frameInput.WasPressed(Key::KEY_EXPOSURE_UP))
        {
            g_renderer->SetExposure(g_renderer->GetExposure() + 0.05f);
        }
        else if (frameInput.WasPressed(Key::KEY_EXPOSURE_DOWN))
        {
            g_renderer->SetExposure(g_renderer->GetExposure() - 0.05f);
        }

        if (frameInput.WasPressed(Key::KEY_CONTRAST_UP))
        {
            g_renderer->SetContrast(g_renderer->GetContrast() + 0.05f);
        }
        else if (frameInput.WasPressed(Key::KEY_CONTRAST_DOWN))
        {
            g_renderer->SetContrast(g_renderer->GetContrast() - 0.05f);
        }

        if (frameInput.WasPressed(Key::KEY_IBL_UP))
        {
            g_renderer->SetIBLStrength(g_renderer->GetIBLStrength() + 0.05f);
        }
        else if (frameInput.WasPressed(Key::KEY_IBL_DOWN))
        {
            g_renderer->SetIBLStrength(g_renderer->GetIBLStrength() - 0.05f);
        }

        if (frameInput.IsDown(Key::KEY_INTERACT))
        {
            m_wantSpawn = true;
        }

        Transform* t = m_flightHelmet->GetComponent<TransformComponent>()->GetTransform();
        t->AddRotation(deltaTime * 10.0f, VEC_UP);

        t = m_damagedHelmet->GetComponent<TransformComponent>()->GetTransform();
        t->AddRotation(deltaTime * 10.0f, VEC_UP);
    }

    void FixedUpdate(float deltaTime) override
    {
        // TODO this sucks
        if (!m_loadingStarted)
        {
            g_ui->ShowLoadingScreen();
            Load();
            m_loadingStarted = true;
        }

        if (!m_loadingFinished)
        {
            if (m_flightHelmetMesh.IsValid() && m_damagedHelmetMesh.IsValid())
            {
                m_loadingFinished = true;
                g_ui->HideLoadingScreen();
                g_world->SetEnabled(true);
            }
        }

        auto body = m_floor->GetComponent<RigidBodyComponent>();
        body->SetAngularVelocity({0, 0.5f, 0});

        if (m_wantSpawn && Time::Now() > m_lastSpawn + 0.1)
        {
            auto pos = m_camera->transform.GetPosition();
            auto vel = m_camera->transform.Forward() * 10.0f;
            ShootHelmet(
                pos,
                {Random::Value(360.0f), Random::Value(360.0f), Random::Value(360.0f)},
                vel
            );
            m_lastSpawn = Time::Now();
            m_wantSpawn = false;
        }
    }

    void Load()
    {
        m_flightHelmetMesh = g_resources->LoadAsync<Mesh>("assets/scenes/FlightHelmet.glb");
        m_flightHelmet     = std::make_shared<Entity>("flight helmet");
        auto trans         = m_flightHelmet->AddComponent<TransformComponent>()->GetTransform();
        m_flightHelmet->AddComponent<MeshComponent>(m_flightHelmetMesh);
        trans->SetEulerRotation({0, 0, 0});
        trans->SetPosition({-0.4f, -0.4f, 0});
        g_world->AddEntity(m_flightHelmet);

        m_damagedHelmetMesh = g_resources->LoadAsync<Mesh>("assets/scenes/DamagedHelmet.glb");
        m_damagedHelmet     = std::make_shared<Entity>("damaged helmet");
        trans               = m_damagedHelmet->AddComponent<TransformComponent>()->GetTransform();
        trans->SetPosition({0.3f, 0, 0});
        trans->SetEulerRotation({90.0f, 0, 0});
        trans->SetScale({0.3f, 0.3f, 0.3f});
        m_damagedHelmet->AddComponent<MeshComponent>(m_damagedHelmetMesh);
        g_world->AddEntity(m_damagedHelmet);

        auto sky = std::make_shared<Entity>("sky");
        sky->AddComponent<SkyComponent>("assets/ibl/cobble");

        g_world->AddEntity(sky);

        g_renderer->SetIBLStrength(0.45f);
        g_renderer->SetExposure(0.8f);
        g_renderer->SetContrast(1.15f);

        m_floor = std::make_shared<Entity>("floor");
        trans   = m_floor->AddComponent<TransformComponent>()->GetTransform();
        trans->SetPosition({0, -1.0f, 0});
        trans->SetRotation(glm::angleAxis(-glm::radians(5.0f), VEC_Z));
        m_floor->AddComponent<BoxMeshComponent>(glm::vec3 {}, glm::vec3 {5.0f, 0.1f, 5.0f});
        auto body = m_floor->AddComponent<RigidBodyComponent>(PhysicsBodyType::BODY_KINEMATIC);
        body->AddCollider(
            PhysicsShapeType::SHAPE_BOX,
            {},
            glm::identity<glm::quat>(),
            {5.0f, 0.1f, 5.0f}
        );
        g_world->AddEntity(m_floor);

        glm::vec3 wall_pos[] = {
            glm::vec3 {-3.0f, -0.75f,     0},
            glm::vec3 { 3.0f, -0.75f,     0},
            glm::vec3 {    0, -0.75f, -3.0f},
            glm::vec3 {    0, -0.75f,  3.0f},
        };
        glm::vec3 wall_size[] = {
            glm::vec3 {0.1f, 0.5f, 3.0f},
            glm::vec3 {0.1f, 0.5f, 3.0f},
            glm::vec3 {3.0f, 0.5f, 0.1f},
            glm::vec3 {3.0f, 0.5f, 0.1f},
        };

        for (int i = 0; i < 4; i++)
        {
            auto wall = std::make_shared<Entity>(std::format("wall {}", i));
            trans     = wall->AddComponent<TransformComponent>()->GetTransform();
            trans->SetPosition(wall_pos[i]);
            wall->AddComponent<BoxMeshComponent>(glm::vec3 {}, wall_size[i]);
            body = wall->AddComponent<RigidBodyComponent>(PhysicsBodyType::BODY_STATIC);
            body->AddCollider(
                PhysicsShapeType::SHAPE_BOX,
                {},
                glm::identity<glm::quat>(),
                wall_size[i]
            );
            g_world->AddEntity(wall);
        }

        auto grassCube = std::make_shared<Entity>("grass");
        trans          = grassCube->AddComponent<TransformComponent>()->GetTransform();
        trans->SetPosition({2.0f, 1.0f, 0});
        auto box =
            grassCube->AddComponent<BoxMeshComponent>(glm::vec3 {}, glm::vec3 {0.5f, 0.5f, 0.5f});
        grassCube->AddComponent<GrassComponent>(box->GetTriangles(), 2.0f);
        g_world->AddEntity(grassCube);

        auto grassPlane = std::make_shared<Entity>("grass");
        trans           = grassPlane->AddComponent<TransformComponent>()->GetTransform();
        trans->SetPosition({10.0f, 0, 0});
        auto plane =
            grassPlane->AddComponent<PlaneMeshComponent>(glm::vec3 {}, glm::vec2 {5.0f, 5.0f});
        grassPlane->AddComponent<GrassComponent>(plane->GetTriangles());
        g_world->AddEntity(grassPlane);
    }

  private:
    void ShootHelmet(glm::vec3 pos, glm::vec3 rot, glm::vec3 vel)
    {
        auto mesh          = g_resources->Load<Mesh>("assets/scenes/DamagedHelmet.glb");
        auto damagedHelmet = std::make_shared<Entity>("damaged helmet");
        auto trans         = damagedHelmet->AddComponent<TransformComponent>()->GetTransform();
        trans->SetPosition(pos);
        trans->SetEulerRotation(rot);
        trans->SetScale({0.25f, 0.25f, 0.25f});
        damagedHelmet->AddComponent<MeshComponent>(mesh);
        auto body = damagedHelmet->AddComponent<RigidBodyComponent>(PhysicsBodyType::BODY_DYNAMIC);
        body->AddCollider(
            PhysicsShapeType::SHAPE_SPHERE,
            {},
            glm::identity<glm::quat>(),
            {0.2f, 0.2f, 0.2f}
        );
        body->SetLinearVelocity(vel);
        body->SetAngularVelocity({Random::Value(5.0f), Random::Value(5.0f), Random::Value(5.0f)});

        g_world->AddEntity(damagedHelmet);
    }

    Camera* m_camera;

    bool m_loadingStarted;
    bool m_loadingFinished;

    ResourceHandle<Mesh> m_flightHelmetMesh;
    ResourceHandle<Mesh> m_damagedHelmetMesh;

    std::shared_ptr<Entity> m_flightHelmet;
    std::shared_ptr<Entity> m_damagedHelmet;
    std::shared_ptr<Entity> m_floor;

    double m_lastSpawn = 0;
    bool   m_wantSpawn = false;
};

int main(int argc, char** argv)
{
    if (!YAR_Init(argc, argv))
    {
        return 1;
    }

    return YAR_Run(std::make_shared<ExampleApp>());
}
