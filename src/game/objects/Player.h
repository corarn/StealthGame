#pragma once
#include "Character.h"

class Player : public Character
{
public:
    explicit Player(SceneBase* owningScene);

    virtual void Init() override;
    virtual void Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;
    virtual void Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec) override;
    virtual void Dispose() override;
};