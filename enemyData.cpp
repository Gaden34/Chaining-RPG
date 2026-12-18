#include "enemyData.h"

EnemyData knight{
	"Knight",
	63, //maxHp
	10, //maxMp
	8, //attack
	5, //mAttack
	25, //expValue
	100.f, //moveSpeed
	"assets/enemyknight.png",
	{
		{ ItemID::ThrowingKnife, 1 },
		{ ItemID::Potion, 1 }  
	}
};

EnemyData bat{
	"Bat",
	52,
	6,
	6,
	2,
	18,
	150.f,
	"assets/batSprite.png",
	{
		{ ItemID::BatFang, 1 },
		{ ItemID::Ether, 1 }
	}
};

EnemyData mandaro{
	"Mandaro",
	65,
	12,
	15,
	17,
	35,
	120.f,
	"assets/MandaroSprite.png",
	{
		{ ItemID::MandaroCrown, 2 },
		{ ItemID::Ether, 1 }
	}
};

EnemyData snake{
	"Snake",
	75,
	15,
	20,
	5,
	40,
	130.f,
	"assets/SnakeSprite.png",
	{
		//{ ItemID::SnakeScale, 1 },
		{ ItemID::Potion, 1 }
	}
};