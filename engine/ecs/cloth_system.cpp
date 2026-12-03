/*****************************************************
 * File: engine/ecs/cloth_system.cpp
 * Description: See cloth_system.h (ADR 0012).
 *****************************************************/
#include "cloth_system.h"
#include "cloth_component.h"
#include "game_object.h"
#include "rigidbody_component.h"
#include "engine/cloth/cloth_ball.h"
#include "engine/physics/collider/collider.h"
#include "engine/scene/scene_loader.h"
#include "scene_manager.h"

#include <vector>

namespace {

// A physics ball the cloths may touch this frame (step 3).
struct Ball {
    GameObject* object = nullptr;
    Rigidbody* body = nullptr;
    cloth::BallBody state;
};

// Active objects with a non-trigger sphere collider and a dynamic Rigidbody component,
// from the physics object list (what the physics step just moved).
void GatherBalls(std::vector<Ball>& out) {
    out.clear();
    SceneBase* scene = SceneManager::Instance().GetCurrentScene();
    if (!scene)
        return;
    for (GameObject* obj : scene->GetObjects()) {
        if (!obj || !obj->IsActive())
            continue;
        const Collider* collider = obj->GetCollider();
        if (!collider || collider->GetType() != ColliderType::SPHERE || collider->IsTrigger())
            continue;
        RigidbodyComponent* rc = obj->GetComponent<RigidbodyComponent>();
        if (!rc || rc->Body().IsKinematic() || !(rc->Body().GetMass() > 0.0f))
            continue;
        Ball ball;
        ball.object = obj;
        ball.body = &rc->Body();
        const DirectX::XMFLOAT3 c = collider->GetWorldCenter();
        const DirectX::XMFLOAT3 v = ball.body->GetVelocity();
        ball.state.center = {c.x, c.y, c.z};
        ball.state.velocity = {v.x, v.y, v.z};
        ball.state.radius = static_cast<const SphereCollider*>(collider)->GetRadius();
        ball.state.mass = ball.body->GetMass();
        out.push_back(ball);
    }
}

void TickCloth(ClothComponent& cc, float dt, bool playing, std::vector<Ball>& balls) {
    cloth::ClothInstance& inst = cc.Instance();
    if (!playing || !cc.settings.collideBalls || balls.empty()) {
        inst.Tick(cc.settings, cc.OwnerPlacement(), dt, playing);
        return;
    }

    // Balls whose path this frame reaches the net (bounds before this step).
    const cloth::Bounds bounds = inst.IsBuilt() ? cloth::ComputeBounds(inst.GetCloth()) : cloth::Bounds{};
    std::vector<Ball*> reaching;
    std::vector<cloth::Sphere> spheres;
    const int tag = cc.settings.ballTag;
    for (Ball& ball : balls) {
        if (tag != cloth::kAnyBallTag && ball.object->GetTagId() != tag)
            continue;
        if (!cloth::BallNearCloth(bounds, ball.state, dt, 0.05f))
            continue;
        reaching.push_back(&ball);
        spheres.push_back(cloth::MakeBallSphere(ball.state, dt));
    }
    inst.Tick(cc.settings, cc.OwnerPlacement(), dt, true, spheres.data(), static_cast<int>(spheres.size()));

    // Write back what the net did to each ball it touched (balls are physics roots, so
    // a world delta is a position delta).
    for (size_t i = 0; i < reaching.size(); ++i) {
        Ball& ball = *reaching[i];
        const cloth::BallUpdate u = cloth::BallAfterStep(ball.state, spheres[i]);
        if (!u.touched)
            continue;
        DirectX::XMFLOAT3 p = ball.object->GetPosition();
        p.x += u.centerDelta.x;
        p.y += u.centerDelta.y;
        p.z += u.centerDelta.z;
        ball.object->SetPosition(p);
        ball.body->SetVelocity({u.velocity.x, u.velocity.y, u.velocity.z});
        ball.state.center += u.centerDelta; // the next cloth sees the updated ball
        ball.state.velocity = u.velocity;
    }
}

void TickTree(GameObject* node, float dt, bool playing, std::vector<Ball>& balls) {
    if (!node || !node->IsActive())
        return;
    if (ClothComponent* cc = node->GetComponent<ClothComponent>()) {
        if (cc->settings.enabled)
            TickCloth(*cc, dt, playing, balls);
    }
    for (const auto& child : node->GetChildren())
        TickTree(child.get(), dt, playing, balls);
}

} // namespace

void ClothSystem_Update(double elapsedTime, bool playing) {
    const float dt = static_cast<float>(elapsedTime);
    std::vector<Ball> balls;
    if (playing && SceneLoader_Uses3DPhysics())
        GatherBalls(balls);
    for (const auto& root : SceneLoader_GetSceneNodes())
        TickTree(root.get(), dt, playing, balls);
}
