#pragma once

#include <Duin/Objects/GameStateMachine.h>

#include <memory>
#include <string>
#include <vector>

class PackedSceneSandbox : public duin::GameState
{
  public:
    PackedSceneSandbox(duin::GameStateMachine &sm);
    ~PackedSceneSandbox();

    void Enter() override;
    void OnEvent(duin::Event e) override;
    void Update(double delta) override;
    void PhysicsUpdate(double delta) override;
    void Draw() override;
    void DrawUI() override;
    void Exit() override;
    void SetPause() override;
    void SetUnpause() override;

    void Tests();

  private:
};
