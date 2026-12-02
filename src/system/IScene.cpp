#include "IScene.h"

#include "../gameobject/gameobject.h"

void SceneBase::Update(std::uint64_t deltaTimeMicrosec)
{
    for (ObjectList& objectList : m_gameobjects)
    {
        for (std::unique_ptr<GameObject>& object : objectList)
        {
            object->Update(deltaTimeMicrosec);
        }
    }

    for (std::uint32_t layer = 0; layer < LAYERMAX; ++layer)
    {
        ObjectList& pendingList = m_pendingAddObjects[layer];
        for (std::unique_ptr<GameObject>& object : pendingList)
        {
            m_gameobjects[layer].push_back(std::move(object));
        }
        pendingList.clear();
    }
}

void SceneBase::Draw(std::uint64_t deltaTimeMicrosec)
{
    for (ObjectList& objectList : m_gameobjects)
    {
        for (std::unique_ptr<GameObject>& object : objectList)
        {
            object->Draw(deltaTimeMicrosec);
        }
    }
}