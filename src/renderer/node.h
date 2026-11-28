#pragma once

#include "../public/ecs/camera.h"
#include "../public/ecs/grass.h"
#include "../public/geometry.h"
#include "../public/material.h"
#include "../public/renderer/data_types.h"
#include "../public/renderer/ibuffer.h"
#include "../public/resource/mesh.h"
#include "../public/transform.h"

#include <glm/gtc/constants.hpp>

#include <memory>

namespace yar
{
class Node
{
  public:
    Node() : m_parent(nullptr), m_mesh(nullptr), m_grass(nullptr)
    {
    }

    ~Node() = default;

    Node(const Node&)            = delete;
    Node(Node&&)                 = delete;
    Node& operator=(const Node&) = delete;
    Node& operator=(Node&&)      = delete;

    const Transform& GetTransform()
    {
        return m_transform;
    }

    void SetTransform(const Transform& transform)
    {
        m_transform = transform;
        UpdateGlobalTransform();
        UpdateAABB();
    }

    const Transform& GetGlobalTransform()
    {
        return m_globalTransform;
    }

    void SetGlobalTransform(const Transform& transform)
    {
        if (m_parent == nullptr)
        {
            SetTransform(transform);
            return;
        }

        SetTransform(transform / m_parent->GetGlobalTransform());
    }

    Node* GetParent()
    {
        return m_parent;
    }

    void SetParent(Node* parent)
    {
        m_parent = parent;
        UpdateGlobalTransform();
        UpdateAABB();
    }

    std::vector<std::shared_ptr<Node>> GetChildren()
    {
        return m_children;
    }

    std::vector<std::shared_ptr<Node>> GetChildrenRecursive()
    {
        std::vector<std::shared_ptr<Node>> children;
        for (const auto& child : m_children)
        {
            // not implmeneted in steamrt gcc14
            // children.append_range(child->GetChildrenRecursive());
            for (const auto& c : child->GetChildrenRecursive())
            {
                children.push_back(c);
            }
        }
        // children.append_range(m_children);
        for (const auto& c : m_children)
        {
            children.push_back(c);
        }
        return children;
    }

    void AddChild(std::shared_ptr<Node> node)
    {
        node->SetParent(this);
        m_children.push_back(node);
    }

    bool FrustumCull(const Camera* camera)
    {
        return !camera->IsInFrustum(m_globalAABB);
    }

    void SetAABB(const AABB& aabb)
    {
        m_aabb = aabb;
    }

    AABB GetAABB()
    {
        return m_aabb;
    }

    void UpdateGlobalTransform()
    {
        if (m_parent)
        {
            m_globalTransform = m_parent->GetGlobalTransform() * m_transform;
        }
        else
        {
            m_globalTransform = m_transform;
        }

        for (const auto& child : m_children)
        {
            child->UpdateGlobalTransform();
        }
    }

    void UpdateAABB()
    {
        m_globalAABB = m_aabb.Transform(m_globalTransform);
        for (const auto& child : m_children)
        {
            child->UpdateAABB();
        }
    }

    bool IsRenderable()
    {
        return GetIndexBuffer() != nullptr && GetVertices() != nullptr && GetMaterial() != nullptr
               && GetMaterial()->GetShader().IsValid();
    }

    std::shared_ptr<IBuffer> GetIndexBuffer()
    {
        if (m_mesh == nullptr)
        {
            return nullptr;
        }
        return m_mesh->GetIndexBuffer();
    }

    const std::vector<ShaderVertex>* GetVertices() const
    {
        if (m_mesh == nullptr)
        {
            return nullptr;
        }
        return m_mesh->GetVertices();
    }

    uint32_t GetIndexCount() const
    {
        if (m_mesh == nullptr)
        {
            return 0;
        }
        return m_mesh->GetIndexCount();
    }

    uint32_t GetVertexCount() const
    {
        if (m_mesh == nullptr)
        {
            return 0;
        }
        return m_mesh->GetVertexCount();
    }

    std::shared_ptr<Material> GetMaterial()
    {
        return m_mesh->GetMaterial();
    }

    void SetMesh(std::shared_ptr<SubMesh> m)
    {
        m_mesh = m;
        SetAABB(m_mesh->GetAABB());
    }

    std::shared_ptr<SubMesh> GetMesh()
    {
        return m_mesh;
    }

    void SetGrass(GrassComponent* grass)
    {
        m_grass = grass;
    }

    GrassComponent* GetGrass()
    {
        return m_grass;
    }

  private:
    Transform                          m_transform;
    Transform                          m_globalTransform;
    AABB                               m_aabb;
    AABB                               m_globalAABB;
    Node*                              m_parent;
    std::vector<std::shared_ptr<Node>> m_children;
    std::shared_ptr<SubMesh>           m_mesh;
    GrassComponent*                    m_grass;
};
}; // namespace yar
