#include "Player.h"

#include <iostream>

Player::Player(SceneBase* owningScene)
    : Character(owningScene)
{
}

void Player::Init()
{
    std::cout << "Player::Init" << std::endl;
}

void Player::Update([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

void Player::Draw([[maybe_unused]] std::uint64_t deltaTimeMicrosec)
{
}

void Player::Dispose()
{
}