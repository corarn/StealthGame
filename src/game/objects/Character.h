#pragma once
#include "../../gameobject/gameobject.h"

class Character : public GameObject
{
public:
    explicit Character(SceneBase* owningScene);
};