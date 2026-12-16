#pragma once

#include "Renderer/AABB.h"
#include "Renderer/Frustum.h"
#include <glm/glm.hpp>
#include <vector>
#include <array>
#include <memory>
#include <unordered_set>

class GameObject;
class CameraComponent;

struct OctreeQueryStats {
    size_t nodeTests = 0;
    size_t objectTests = 0;
    size_t GetTotalTests() const { return nodeTests + objectTests; }
};

// ─── Octree Node ─────────────────────────────────────────────────────────────
class OctreeNode {
public:
    OctreeNode(const AABB& bounds, int depth, int maxObjects, int maxDepth, OctreeNode* parent = nullptr);
    ~OctreeNode();

    bool IsLeaf() const { return children[0] == nullptr; }

    // Subdivides this node into 8 octants and redistributes objects
    bool Subdivide();

    // Inserts a GameObject into this node or one of its children
    void Insert(GameObject* go);

    // Removes a GameObject from this node or its children
    bool Remove(GameObject* go);

    // Spatial queries (iterative traversal)
    void CollectIntersections(const AABB& queryBox, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    void CollectIntersections(const BoundingSphere& querySphere, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    template<typename PRIMITIVE>
    void CollectIntersections(std::vector<GameObject*>& outCandidates, const PRIMITIVE& primitive, OctreeQueryStats* stats = nullptr) const;
    void CollectRay(const Ray& ray, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    void CollectFrustum(const Frustum& frustum, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    void CollectFrustum(const CameraComponent* camera, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    void CollectAllObjects(std::vector<GameObject*>& outObjects) const;

    // Debug rendering
    void Draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec4& color) const;

    // Statistics
    size_t GetNodeCount() const;
    size_t GetObjectCount() const;
    int GetMaxDepthReached() const;

private:
    static AABB GetObjectGlobalAABB(const GameObject* go);

public:
    AABB bounds;
    int depth = 0;
    int maxObjects = 4;
    int maxDepth = 6;
    OctreeNode* parent = nullptr;

    std::vector<GameObject*> objects;
    std::array<std::unique_ptr<OctreeNode>, 8> children;
};

// ─── Octree Acceleration Structure ───────────────────────────────────────────
class Octree {
public:
    Octree();
    explicit Octree(const AABB& initialBounds, int maxObjects = 4, int maxDepth = 6);
    ~Octree();

    // Initialize or reset Octree with specified root bounds
    void Create(const AABB& bounds, int maxObjectsPerNode = 4, int maximumDepth = 6);
    void Clear();

    // Insert, remove, and update GameObjects
    void Insert(GameObject* go);
    bool Remove(GameObject* go);
    void Update(GameObject* go);

    // Batch build and rebuild
    void Build(const std::vector<GameObject*>& gameObjects);
    void Rebuild();

    // Spatial, Ray and Frustum Culling queries
    std::vector<GameObject*> Query(const AABB& queryBox) const;
    std::vector<GameObject*> Query(const BoundingSphere& querySphere) const;
    template<typename PRIMITIVE>
    void QueryIntersections(std::vector<GameObject*>& outCandidates, const PRIMITIVE& primitive, OctreeQueryStats* stats = nullptr) const;
    std::vector<GameObject*> QueryRay(const Ray& ray) const;
    void QueryRay(const Ray& ray, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    std::vector<GameObject*> QueryFrustum(const Frustum& frustum) const;
    void QueryFrustum(const Frustum& frustum, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    std::vector<GameObject*> QueryFrustum(const CameraComponent* camera) const;
    void QueryFrustum(const CameraComponent* camera, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats = nullptr) const;
    bool Contains(GameObject* go) const { return allObjects.find(go) != allObjects.end(); }

    // Debug drawing of octree wireframe boxes
    void Draw(const glm::mat4& view, const glm::mat4& projection,
              const glm::vec4& color = {0.0f, 0.85f, 0.95f, 1.0f}) const;

    // Configuration accessors
    int GetMaxObjects() const { return maxObjects; }
    void SetMaxObjects(int count) { maxObjects = count; }

    int GetMaxDepth() const { return maxDepth; }
    void SetMaxDepth(int depth) { maxDepth = depth; }

    const AABB& GetBounds() const { return rootBounds; }
    OctreeNode* GetRoot() const { return root.get(); }
    bool IsEmpty() const { return root == nullptr; }

    // Statistics
    size_t GetNodeCount() const;
    size_t GetObjectCount() const;
    int GetMaxDepthReached() const;

private:
    static AABB GetObjectGlobalAABB(const GameObject* go);

private:
    void ExpandRootToFit(const AABB& objectAABB);

private:
    std::unique_ptr<OctreeNode> root = nullptr;
    AABB rootBounds;
    int maxObjects = 4;
    int maxDepth = 6;
    std::unordered_set<GameObject*> allObjects;
};

template<typename PRIMITIVE>
inline void OctreeNode::CollectIntersections(std::vector<GameObject*>& outCandidates, const PRIMITIVE& primitive, OctreeQueryStats* stats) const {
    std::vector<const OctreeNode*> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        const OctreeNode* node = stack.back();
        stack.pop_back();
        if (!node) continue;

        if (stats) ++stats->nodeTests;
        if (!primitive.Intersects(node->bounds)) {
            continue;
        }

        for (GameObject* go : node->objects) {
            if (!go) continue;
            if (stats) ++stats->objectTests;
            if (primitive.Intersects(GetObjectGlobalAABB(go))) {
                outCandidates.push_back(go);
            }
        }

        if (!node->IsLeaf()) {
            for (int i = 0; i < 8; ++i) {
                if (node->children[i]) {
                    stack.push_back(node->children[i].get());
                }
            }
        }
    }
}

template<typename PRIMITIVE>
inline void Octree::QueryIntersections(std::vector<GameObject*>& outCandidates, const PRIMITIVE& primitive, OctreeQueryStats* stats) const {
    outCandidates.clear();
    if (root) {
        root->CollectIntersections(outCandidates, primitive, stats);
    }
}
