#pragma once
#include <vector>
#include <map>
#include <unordered_map>
#include <random>
#include <string>
#include <initializer_list>
#include <SFML/Graphics.hpp>
#include "player.h"
#include "enemy.h"
#include "enemyData.h"
#include "messageLog.h"
#include "menu.h"
#include "chainSystem.h"
#include "inputHandler.h"
#include "animation.h"

class Inventory;
class SpawnPool;

enum class CombatState {
	PlayerTurn,
	SkillMenu,
	ItemMenu,
	SelectingTarget,
	ChoosingQueuedActions,
	PlayerAnimation,
	EnemyTurn,
	EnemyAnimation,
	Victory,
	Defeat
};

// ActionType is defined in chainSystem.h to avoid circular includes.

struct QueuedAction {
	ActionType type = ActionType::None;
	
	Character* actor = nullptr;
	Character* target = nullptr;
	int targetInstanceId = -1;
	int actionId = -1;
	Skill* skill = nullptr;
	ItemData* item = nullptr;
};

enum class PendingSkillPhase {
	ScreenEffect,
	SkillAnimation
};

struct PendingSkillAction {
	QueuedAction action;
	int effectID = -1;
	PendingSkillPhase phase = PendingSkillPhase::SkillAnimation;
	float elapsedTime = 0.f;
	// Number of hit events already applied for this pending action.
	int appliedHits = 0;
	int totalDamage = 0;
};

struct ActiveAnimation {
	Character* character = nullptr;
	sf::Vector2f startPosition;
	sf::Vector2f targetPosition;
	float duration = 0.f;
	float elapsedTime = 0.f;
	bool isActive = false;
};

struct ActionTimeline {
	std::string animationName;
	std::vector<float> hitTimes;
};

// A one-off visual effect (e.g. a spell dropping onto its target) played over the target's sprite.
struct CombatVisualEffect {
	int effectID = -1;
	Animation animation;
	sf::Sprite sprite;
	sf::Vector2f startPosition;
	sf::Vector2f targetPosition;
	float dropDuration = 0.5f;
	float elapsedTime = 0.f;
	float delay = 0.f; // holds the effect back so multi-hit skills stagger their drops
	EffectAnchor anchor = EffectAnchor::Target;
};

struct EncounterEntry {
	const EnemyData* data = nullptr;
	int count = 1;
};

struct ItemActionResult {
	int totalDamge = 0;
	int totalHpRestored = 0;
	int totalMpRestored = 0;
};

class CombatMenu : public Menu {
public:
	enum class MenuOption { Attack, Skill, Item, Defend, Count };

private:
	std::vector<MenuOption> availableOptions;

public:
	CombatMenu();
	void draw(sf::RenderTarget& target);
	MenuOption getSelectedOption();

};

class QueuedActionMenu : public Menu {
private:


public:
	QueuedActionMenu();
	void populate(const std::vector<QueuedAction>& actions);
	void draw(sf::RenderTarget& target);

};

class Combat {
private:
	sf::Texture backgroundTexture;
	sf::Sprite background;
	sf::Texture pointerTexture;
	sf::Sprite pointerSprite;
	CombatState currentState;
	std::vector<Player>& party;
	std::vector<Enemy> enemies;
	int nextEnemyInstanceId = 0;
	std::vector<ActiveAnimation> activeAnimations;
	std::vector<PendingSkillAction> pendingSkillActions;
	std::unordered_map<std::string, sf::Texture> effectTextures;
	std::unordered_map<std::string, AnimationAsset> effectAssets;
	std::vector<CombatVisualEffect> skillEffects;
	int nextEffectID = 0;
	int nextActionId = 1;
	std::mt19937& rng;
	CombatMenu menu;
	SkillMenu skillMenu;
	ItemMenu itemMenu;
	QueuedActionMenu queuedActionMenu;
	ChainSystem chain;
	MessageLog& messageLog;
	QueuedAction currentAction;
	std::vector<QueuedAction> actionQueue;
	std::map<ItemID, int> queuedConsumableCounts;
	std::vector<Character*> validTargets;
	//Item* pendingItem = nullptr;

	float animationTimer = 0.f;
	float victoryDelayTimer = 0.f;
	bool victoryDelayActive = false;
	int activePlayerIndex = 0;
	int activeEnemyIndex = 0;
	int validTargetIndex = 0;
	std::vector<bool> playerActed;
	std::vector<bool> enemyActed;
	sf::Font font;

public:

	Combat(std::vector<Player>& p, MessageLog& m, std::mt19937& rng);
	void update(float dt, const InputHandler& input);
	void draw(sf::RenderTarget& target);
	void start(const SpawnPool* spawnPool);
	//void start(const EnemyData& data) { start({ EnemySpawn{ &data, 1 } }); }
	CombatState getState();
	bool isVictoryDisplayComplete();

private:
	void handlePlayerTurn(const InputHandler& input);
	void handleSkillMenu(const InputHandler& input);
	void handleItemMenu(const InputHandler& input);
	void buildValidTargets();
	void beginTargeting();
	void targetCharacter(const InputHandler& input);
	void drawTargetPointer(sf::RenderTarget& target);
	void drawActivePlayerName(sf::RenderTarget& target);
	int randomRange(int min, int max);
	void performAttack(QueuedAction& action);
	void initiateSkill(QueuedAction& action);
	void resolveSkill(QueuedAction& action);
	void initiateItem(QueuedAction& action);
	void performItem(QueuedAction& action);
	void calculateSkillDamage(Skill* skill, Character* actor, Character* target);
	int applySkillHit(Skill* skill, Character* actor, Character* target);
	ItemActionResult applyItemEffects(const ItemData& item, Character* actor, Character* target);
	int applyItemHit(const ItemData& item, Character* actor, Character* target);
	void handleSteal (Skill* skill, Character* actor, Character* target);
	void executeAction(QueuedAction& action);
	void handleQueuedActionMenu(const InputHandler& input);
	void handleEnemyTurn();
	void updateAnimations(float dt);
	void updatePlayerAnimation(float dt);
	void updateEnemyAnimation(float dt);
	bool loadEffectAnimation(const std::string& animationName);
	int triggerEffect(const std::string& animationName, Character* caster, Character* target, int instanceCount = 1);
	int triggerSkillEffect(const std::string& animationName, Character& target, int instanceCount = 1);
	int triggerScreenEffect(const std::string& animationName);
	ActionTimeline timelineFor(const QueuedAction& action);
	bool animationFinished(int effectID) const;
	void updateSkillEffect(float dt);
	void updatePendingSkills(float dt);
	void drawSkillEffect(sf::RenderTarget& target);
	const EnemyData* getEnemyData(const std::string& enemyID) const;
	std::vector<EncounterEntry> makeRandomEncounter(const SpawnPool* spawnPool);
	void handleDeath(Character& character);
	void eraseDeadEnemies();
	void advanceActivePlayer();
	void resetEnemyIndex();
	int getQueuedConsumableCount(ItemID itemID) const;
	bool canQueueConsumableItem(const ItemData& item, const Inventory& inventory) const;
	void reserveConsumableItem(const ItemData& item);
	void releaseConsumableItemReservation(const ItemData& item);
};
