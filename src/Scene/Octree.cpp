#include "Octree.h"
#include "Scene/GameObject.h"
#include "Scene/CameraComponent.h"
#include <algorithm>

// ═════════════════════════════════════════════════════════════════════════════
// OctreeNode Implementation
// ═════════════════════════════════════════════════════════════════════════════

OctreeNode::OctreeNode(const AABB& bounds, int depth, int maxObjects, int maxDepth, OctreeNode* parent)
    : bounds(bounds), depth(depth), maxObjects(maxObjects), maxDepth(maxDepth), parent(parent) {
    for (auto& child : children) {
        child = nullptr;
    }
}

OctreeNode::~OctreeNode() = default;

AABB OctreeNode::GetObjectGlobalAABB(const GameObject* go) {
    return go ? go->GetGlobalAABB() : AABB();
}

bool OctreeNode::Subdivide() {
    if (!IsLeaf() || depth >= maxDepth) {
        return false;
    }

    glm::vec3 center = bounds.GetCenter();

    // Create 8 sub-octants
    for (int i = 0; i < 8; ++i) {
        glm::vec3 childMin = bounds.minPoint;
        glm::vec3 childMax = center;

        if (i & 1) { childMin.x = center.x; childMax.x = bounds.maxPoint.x; }
        if (i & 2) { childMin.y = center.y; childMax.y = bounds.maxPoint.y; }
        if (i & 4) { childMin.z = center.z; childMax.z = bounds.maxPoint.z; }

        children[i] = std::make_unique<OctreeNode>(AABB(childMin, childMax), depth + 1, maxObjects, maxDepth, this);
    }

    // Redistribute existing objects to child nodes where possible
    std::vector<GameObject*> remainingObjects;
    for (GameObject* go : objects) {
        if (!go) continue;

        AABB goAABB = go->GetGlobalAABB();
        bool placedInChild = false;

        if (goAABB.IsValid()) {
            for (int i = 0; i < 8; ++i) {
                if (children[i]->bounds.Contains(goAABB)) {
                    children[i]->Insert(go);
                    placedInChild = true;
                    break;
                }
            }
        }

        // If the object straddles dividing boundaries, keep it in this node
        if (!placedInChild) {
            remainingObjects.push_back(go);
        }
    }

    objects = std::move(remainingObjects);
    return true;
}

void OctreeNode::Insert(GameObject* go) {
    if (!go) return;

    AABB goAABB = go->GetGlobalAABB();
    if (!goAABB.IsValid()) return;

    if (IsLeaf()) {
        if (std::find(objects.begin(), objects.end(), go) == objects.end()) {
            objects.push_back(go);
        }

        // Subdivide if object threshold exceeded and maximum depth not yet reached
        if (static_cast<int>(objects.size()) > maxObjects && depth < maxDepth) {
            Subdivide();
        }
    } else {
        // Try placing the object entirely into one of the 8 children
        bool placedInChild = false;
        for (int i = 0; i < 8; ++i) {
            if (children[i]->bounds.Contains(goAABB)) {
                children[i]->Insert(go);
                placedInChild = true;
                break;
            }
        }

        // If it straddles children boundaries, retain it in this node
        if (!placedInChild) {
            if (std::find(objects.begin(), objects.end(), go) == objects.end()) {
                objects.push_back(go);
            }
        }
    }
}

bool OctreeNode::Remove(GameObject* go) {
    if (!go) return false;

    auto it = std::find(objects.begin(), objects.end(), go);
    if (it != objects.end()) {
        objects.erase(it);
        return true;
    }

    if (!IsLeaf()) {
        for (int i = 0; i < 8; ++i) {
            if (children[i]->Remove(go)) {
                return true;
            }
        }
    }
    return false;
}

void OctreeNode::CollectIntersections(const AABB& queryBox, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    std::vector<const OctreeNode*> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        const OctreeNode* node = stack.back();
        stack.pop_back();
        if (!node) continue;

        if (stats) ++stats->nodeTests;
        if (!node->bounds.Intersects(queryBox)) {
            continue;
        }

        for (GameObject* go : node->objects) {
            if (!go) continue;
            if (stats) ++stats->objectTests;
            if (go->GetGlobalAABB().Intersects(queryBox)) {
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

void OctreeNode::CollectIntersections(const BoundingSphere& querySphere, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    CollectIntersections<BoundingSphere>(outCandidates, querySphere, stats);
}

void OctreeNode::CollectRay(const Ray& ray, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    std::vector<const OctreeNode*> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        const OctreeNode* node = stack.back();
        stack.pop_back();
        if (!node) continue;

        if (stats) ++stats->nodeTests;
        float tNear = 0.0f, tFar = 0.0f;
        if (!node->bounds.Intersects(ray, tNear, tFar)) {
            continue;
        }

        for (GameObject* go : node->objects) {
            if (!go) continue;
            if (stats) ++stats->objectTests;
            float goNear = 0.0f, goFar = 0.0f;
            if (go->GetGlobalAABB().Intersects(ray, goNear, goFar)) {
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

void OctreeNode::CollectFrustum(const Frustum& frustum, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    std::vector<const OctreeNode*> stack;
    stack.push_back(this);

    while (!stack.empty()) {
        const OctreeNode* node = stack.back();
        stack.pop_back();
        if (!node) continue;

        if (stats) ++stats->nodeTests;
        // Frustum vs AABB test (hierarchical spatial culling):
        FrustumAABBResult res = frustum.TestAABB(node->bounds);
        if (res == FrustumAABBResult::Outside) {
            // Node is completely outside: cull this entire branch!
            continue;
        }

        if (res == FrustumAABBResult::Inside) {
            // Node is completely inside: all objects in this branch are visible without further plane tests
            node->CollectAllObjects(outCandidates);
            continue;
        }

        // Node intersects frustum boundaries: test objects directly and push children
        for (GameObject* go : node->objects) {
            if (!go) continue;
            if (stats) ++stats->objectTests;
            if (frustum.ContainsAABB(go->GetGlobalAABB())) {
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

void OctreeNode::CollectFrustum(const CameraComponent* camera, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    if (!camera) return;
    CollectFrustum(camera->GetFrustum(), outCandidates, stats);
}

void OctreeNode::CollectAllObjects(std::vector<GameObject*>& outObjects) const {
    for (GameObject* go : objects) {
        if (go) outObjects.push_back(go);
    }
    if (!IsLeaf()) {
        for (int i = 0; i < 8; ++i) {
            children[i]->CollectAllObjects(outObjects);
        }
    }
}

void OctreeNode::Draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec4& color) const {
    bounds.Draw(view, projection, color);

    if (!IsLeaf()) {
        for (int i = 0; i < 8; ++i) {
            children[i]->Draw(view, projection, color);
        }
    }
}

size_t OctreeNode::GetNodeCount() const {
    size_t count = 1;
    if (!IsLeaf()) {
        for (int i = 0; i < 8; ++i) {
            count += children[i]->GetNodeCount();
        }
    }
    return count;
}

size_t OctreeNode::GetObjectCount() const {
    size_t count = objects.size();
    if (!IsLeaf()) {
        for (int i = 0; i < 8; ++i) {
            count += children[i]->GetObjectCount();
        }
    }
    return count;
}

int OctreeNode::GetMaxDepthReached() const {
    if (IsLeaf()) {
        return depth;
    }
    int maxChildDepth = depth;
    for (int i = 0; i < 8; ++i) {
        maxChildDepth = std::max(maxChildDepth, children[i]->GetMaxDepthReached());
    }
    return maxChildDepth;
}

// ═════════════════════════════════════════════════════════════════════════════
// Octree Implementation
// ═════════════════════════════════════════════════════════════════════════════

Octree::Octree()
    : rootBounds(glm::vec3(-25.0f), glm::vec3(25.0f)), maxObjects(4), maxDepth(6) {
    Create(rootBounds, maxObjects, maxDepth);
}

Octree::Octree(const AABB& initialBounds, int maxObjects, int maxDepth)
    : rootBounds(initialBounds), maxObjects(maxObjects), maxDepth(maxDepth) {
    Create(rootBounds, maxObjects, maxDepth);
}

Octree::~Octree() {
    Clear();
}

void Octree::Create(const AABB& bounds, int maxObjectsPerNode, int maximumDepth) {
    Clear();
    rootBounds = bounds.IsValid() ? bounds : AABB(glm::vec3(-25.0f), glm::vec3(25.0f));
    maxObjects = maxObjectsPerNode;
    maxDepth = maximumDepth;
    root = std::make_unique<OctreeNode>(rootBounds, 0, maxObjects, maxDepth);
}

void Octree::Clear() {
    root.reset();
    allObjects.clear();
}

void Octree::ExpandRootToFit(const AABB& objectAABB) {
    if (!objectAABB.IsValid()) return;

    AABB newBounds = rootBounds;
    newBounds.Enclose(objectAABB);

    // Expand margin by 20% to prevent continuous re-expansions
    glm::vec3 center = newBounds.GetCenter();
    glm::vec3 halfSize = newBounds.GetHalfSize() * 1.25f;
    newBounds = AABB(center - halfSize, center + halfSize);

    // Save existing objects
    std::vector<GameObject*> objs(allObjects.begin(), allObjects.end());
    Create(newBounds, maxObjects, maxDepth);

    for (GameObject* go : objs) {
        if (go) {
            allObjects.insert(go);
            if (root) root->Insert(go);
        }
    }
}

void Octree::Insert(GameObject* go) {
    if (!go) return;

    AABB goAABB = go->GetGlobalAABB();
    if (!goAABB.IsValid()) return;

    if (!root) {
        Create(goAABB, maxObjects, maxDepth);
    }

    if (!rootBounds.Contains(goAABB)) {
        ExpandRootToFit(goAABB);
    }

    allObjects.insert(go);
    if (root) {
        root->Insert(go);
    }
}

bool Octree::Remove(GameObject* go) {
    if (!go) return false;

    allObjects.erase(go);
    if (root) {
        return root->Remove(go);
    }
    return false;
}

void Octree::Update(GameObject* go) {
    if (!go) return;

    Remove(go);
    Insert(go);
}

void Octree::Build(const std::vector<GameObject*>& gameObjects) {
    Clear();

    AABB combinedBounds;
    std::vector<GameObject*> validObjects;

    for (GameObject* go : gameObjects) {
        if (!go) continue;
        AABB aabb = go->GetGlobalAABB();
        if (aabb.IsValid()) {
            combinedBounds.Enclose(aabb);
            validObjects.push_back(go);
        }
    }

    if (!combinedBounds.IsValid()) {
        combinedBounds = AABB(glm::vec3(-25.0f), glm::vec3(25.0f));
    } else {
        // Add 15% safety padding
        glm::vec3 center = combinedBounds.GetCenter();
        glm::vec3 halfSize = combinedBounds.GetHalfSize() * 1.15f;
        // Ensure a minimum size
        halfSize = glm::max(halfSize, glm::vec3(5.0f));
        combinedBounds = AABB(center - halfSize, center + halfSize);
    }

    Create(combinedBounds, maxObjects, maxDepth);

    for (GameObject* go : validObjects) {
        Insert(go);
    }
}

void Octree::Rebuild() {
    std::vector<GameObject*> objs(allObjects.begin(), allObjects.end());
    Build(objs);
}

std::vector<GameObject*> Octree::Query(const AABB& queryBox) const {
    std::vector<GameObject*> result;
    if (root && queryBox.IsValid()) {
        root->CollectIntersections(queryBox, result);
    }
    return result;
}

std::vector<GameObject*> Octree::Query(const BoundingSphere& querySphere) const {
    std::vector<GameObject*> result;
    if (root && querySphere.radius >= 0.0f) {
        root->CollectIntersections(querySphere, result);
    }
    return result;
}

std::vector<GameObject*> Octree::QueryRay(const Ray& ray) const {
    std::vector<GameObject*> result;
    QueryRay(ray, result);
    return result;
}

void Octree::QueryRay(const Ray& ray, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    outCandidates.clear();
    if (!root) return;

    root->CollectRay(ray, outCandidates, stats);

    std::sort(outCandidates.begin(), outCandidates.end());
    outCandidates.erase(std::unique(outCandidates.begin(), outCandidates.end()), outCandidates.end());
}

std::vector<GameObject*> Octree::QueryFrustum(const Frustum& frustum) const {
    std::vector<GameObject*> result;
    QueryFrustum(frustum, result);
    return result;
}

void Octree::QueryFrustum(const Frustum& frustum, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    outCandidates.clear();
    if (root) {
        root->CollectFrustum(frustum, outCandidates, stats);
    }
}

std::vector<GameObject*> Octree::QueryFrustum(const CameraComponent* camera) const {
    std::vector<GameObject*> result;
    QueryFrustum(camera, result);
    return result;
}

void Octree::QueryFrustum(const CameraComponent* camera, std::vector<GameObject*>& outCandidates, OctreeQueryStats* stats) const {
    outCandidates.clear();
    if (root && camera) {
        root->CollectFrustum(camera->GetFrustum(), outCandidates, stats);
    }
}

void Octree::Draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec4& color) const {
    if (root) {
        root->Draw(view, projection, color);
    }
}

size_t Octree::GetNodeCount() const {
    return root ? root->GetNodeCount() : 0;
}

size_t Octree::GetObjectCount() const {
    return root ? root->GetObjectCount() : 0;
}

int Octree::GetMaxDepthReached() const {
    return root ? root->GetMaxDepthReached() : 0;
}
