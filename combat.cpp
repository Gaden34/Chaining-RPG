#include "combat.h"
#include "item.h"
#include "textUtils.h"
#include "exploration.h"
#include <iostream>
#include <algorithm>


Combat::Combat(std::vector<Player>& p, MessageLog& m, std::mt19937& rng) : party(p), messageLog(m), rng(rng) {
	currentState = CombatState::PlayerTurn;
	backgroundTexture.loadFromFile("assets/battleBG.png");
	background.setTexture(backgroundTexture);
	font.loadFromFile("assets/Roboto_Condensed-Black.ttf");
	pointerTexture.loadFromFile("assets/targetPointer.png");
	pointerSprite.setTexture(pointerTexture);

}

void Combat::update(float dt, const InputHandler& input) {

	chain.update(dt);
	updateSkillEffect(dt);
	updatePendingSkills(dt);

	switch (currentState) {
	case CombatState::PlayerTurn:
		handlePlayerTurn(input);
		break;

	case CombatState::SkillMenu:
		handleSkillMenu(input);
		break;

	case CombatState::ItemMenu:
		handleItemMenu(input);
		break;

	case CombatState::SelectingTarget:
		targetCharacter(input);
		break;

	case CombatState::ChoosingQueuedActions:
		handleQueuedActionMenu(input);
		break;

	case CombatState::PlayerAnimation:
		updatePlayerAnimation(dt);
		break;

	case CombatState::EnemyTurn:
		handleEnemyTurn();
		break;

	case CombatState::EnemyAnimation:
		updateEnemyAnimation(dt);
		break;

	case CombatState::Victory:
		if (skillEffects.empty()) {
			victoryDelayActive = true;
			victoryDelayTimer += dt;
		}
		break;


	}

}

void Combat::draw(sf::RenderTarget& target) {

	target.draw(background);

	for (auto& player : party) {
		player.drawCombat(target);
	}
	for (auto& enemy : enemies) {
		enemy.draw(target);
	}

	drawSkillEffect(target);

	messageLog.draw(target);
	chain.draw(target, font);

switch (currentState) {	
case CombatState::PlayerTurn:
	
	drawActivePlayerName(target);
	menu.draw(target);
	break;

case CombatState::SkillMenu:
	drawActivePlayerName(target);
	skillMenu.draw(target);
	break;

case CombatState::ItemMenu:
	drawActivePlayerName(target);	
	itemMenu.draw(target);
	break;

case CombatState::SelectingTarget:
	drawTargetPointer(target);
	break;

case CombatState::ChoosingQueuedActions:
	queuedActionMenu.draw(target);
	break;
}

}

void Combat::start(const SpawnPool* spawnPool) {
	auto encounter = makeRandomEncounter(spawnPool);
	currentState = CombatState::PlayerTurn;
	activePlayerIndex = 0;
	activeEnemyIndex = 0;
	playerActed.assign(party.size(), false);
	enemyActed.clear();
	actionQueue.clear();
	queuedConsumableCounts.clear();
	currentAction = {};
	skillEffects.clear();
	// Clear any pending visual/skill state from a previous combat so pointers to old
	// characters don't get used when a new battle starts.
	pendingSkillActions.clear();
	activeAnimations.clear();
	animationTimer = 0.f;
	nextEffectID = 0;
	nextActionId = 1;
	menu.reset();
	itemMenu.reset();
	enemies.clear();

	for (const EncounterEntry& entry : encounter) {
		if (entry.data == nullptr || entry.count <= 0) {
			continue; // Skip invalid entries
		}
		for (int i = 0; i < entry.count; ++i) {
			enemies.emplace_back(*entry.data);
			// assign a stable instance id so queued actions can later resolve
			enemies.back().setInstanceId(nextEnemyInstanceId++);
		}
	}

	if (enemies.empty()) return;


	for (int i = 0; i < party.size(); i++) {
		party[i].setBattleSpritePosition(155.f, 175.f + i * 55);
		party[i].setStatsOutdated(true);
	}

	for (int i = 0; i < enemies.size(); i++) {
		enemies[i].setPosition(465.f, 180.f + i * 40);
	}

	enemyActed.assign(enemies.size(), false);

}

CombatState Combat::getState() {
	return currentState;
}

void Combat::handlePlayerTurn(const InputHandler& input) {
	if (currentState != CombatState::PlayerTurn) return;

	if (input.wasPressed(InputAction::MenuLeft)) {
			activePlayerIndex = (activePlayerIndex - 1 + (int)party.size()) % (int)party.size();
			menu.reset();
		}
	if (input.wasPressed(InputAction::MenuRight)) {
			activePlayerIndex = (activePlayerIndex + 1) % (int)party.size();
			menu.reset();
		}

	if (input.wasPressed(InputAction::Cancel)) {
		CombatState returnState = CombatState::PlayerTurn;

		if (currentAction.type == ActionType::Skill) {
			returnState = CombatState::SkillMenu;
		} else if (currentAction.type == ActionType::Item) {
			returnState = CombatState::ItemMenu;
		}
		currentAction = {};
		currentState = returnState;
	}
	

	if (playerActed[activePlayerIndex]) return;

	/*if (inItemMenu) {
		if (input.wasPressed(InputAction::MenuUp))
			itemMenu.moveUp();
		if (input.wasPressed(InputAction::MenuDown))
			itemMenu.moveDown();
		if (input.wasPressed(InputAction::Confirm)) {
			const auto& slots = party[activePlayerIndex].getInventory().getItems();
			int index = itemMenu.getSelectedIndex();
			if (!slots.empty() && index >= 0 && index < (int)slots.size()) {
				const ItemData* item = ItemDatabase::getItemByID(slots[index].itemID);
				if (item) {
					if (!canQueueConsumableItem(*item, party[activePlayerIndex].getInventory())) {
						messageLog.addMessage("No more " + item->name + " left to queue.", sf::Color::Red);
					} else {
					currentAction = {};
					currentAction.type = ActionType::Item;
					currentAction.actor = &party[activePlayerIndex];
					currentAction.item = const_cast<ItemData*>(item);
					beginTargeting();
					}
				}
			}
		}
		if (input.wasPressed(InputAction::Cancel)) {
			inItemMenu = false;
			itemMenu.reset();
		}
	}
	else if (inSkillMenu) {
		if (input.wasPressed(InputAction::MenuUp))
			skillMenu.moveUp();
		if (input.wasPressed(InputAction::MenuDown))
			skillMenu.moveDown();
		if (input.wasPressed(InputAction::Confirm)) {
			int index = skillMenu.getSelectedIndex();
			if (index == -1) {
				inSkillMenu = false;
				skillMenu.reset();
				menu.setLastEnterPressed(true);
			}
			else {
				currentAction = {};
				currentAction.type = ActionType::Skill;
				currentAction.actor = &party[activePlayerIndex];
				currentAction.skill = party[activePlayerIndex].getSkillByIndex(index);
				beginTargeting();
			}
		}
		if (input.wasPressed(InputAction::Cancel)) {
			inSkillMenu = false;
			skillMenu.reset();
		}
	}*/
	else {
		if (input.wasPressed(InputAction::MenuUp))
			menu.moveUp();
		if (input.wasPressed(InputAction::MenuDown))
			menu.moveDown();
		if (input.wasPressed(InputAction::Confirm)) {
			CombatMenu::MenuOption selectedOption = menu.getSelectedOption();
			switch (selectedOption) {
			case CombatMenu::MenuOption::Attack:
				currentAction = {};
				currentAction.type = ActionType::Attack;
				currentAction.actor = &party[activePlayerIndex];
				currentAction.actionId = nextActionId++;
				menu.setLastEnterPressed(true);
				beginTargeting();
				break;
			case CombatMenu::MenuOption::Skill:
				skillMenu.populate(party[activePlayerIndex].getSkills());
				skillMenu.setLastEnterPressed(true);
				currentState = CombatState::SkillMenu;
				break;
			case CombatMenu::MenuOption::Item:
				itemMenu.populate(party[activePlayerIndex].getInventory(), 352.f, 300.f, 4);
				itemMenu.setLastEnterPressed(true);
				currentState = CombatState::ItemMenu;
				break;
			case CombatMenu::MenuOption::Defend:
				break;
			default:
				break;
			}
		}
	}
}

void Combat::buildValidTargets() {
	validTargets.clear();
	for (auto& player : party) {
		if (player.isAlive())
			validTargets.push_back(&player);
	}

	for (auto& enemy : enemies) {
		if (enemy.isAlive())
			validTargets.push_back(&enemy);
	}
}

void Combat::handleSkillMenu(const InputHandler& input) {
	if (input.wasPressed(InputAction::MenuUp))
		skillMenu.moveUp();
	if (input.wasPressed(InputAction::MenuDown))
		skillMenu.moveDown();
	if (input.wasPressed(InputAction::Confirm)) {
		int index = skillMenu.getSelectedIndex();
		if (index == -1) {
			currentState = CombatState::PlayerTurn;
			skillMenu.reset();
		}
		else {
			Skill* selectedSkill = party[activePlayerIndex].getSkillByIndex(index);
			if (selectedSkill == nullptr) {
				return;
			}

			if (party[activePlayerIndex].getMp() < selectedSkill->getMpCost()) {
				messageLog.addMessage("Not enough MP!", sf::Color::Red);
				return;
			}

			currentAction = {};
			currentAction.type = ActionType::Skill;
			currentAction.actor = &party[activePlayerIndex];
			currentAction.skill = selectedSkill;
			currentAction.actionId = nextActionId++;
			beginTargeting();
		}
	}
	if (input.wasPressed(InputAction::Cancel)) {
		currentState = CombatState::PlayerTurn;
		skillMenu.reset();
	}
}

void Combat::handleItemMenu(const InputHandler& input) {
	if (input.wasPressed(InputAction::MenuUp))
		itemMenu.moveUp();
	if (input.wasPressed(InputAction::MenuDown))
		itemMenu.moveDown();
	if (input.wasPressed(InputAction::Confirm)) {
		const auto& slots = party[activePlayerIndex].getInventory().getItems();
		int index = itemMenu.getSelectedIndex();
		if (!slots.empty() && index >= 0 && index < (int)slots.size()) {
			const ItemData* item = ItemDatabase::getItemByID(slots[index].itemID);
			if (item) {
				if (!canQueueConsumableItem(*item, party[activePlayerIndex].getInventory())) {
					messageLog.addMessage("No more " + item->name + " left to queue.", sf::Color::Red);
				}
				else {
					currentAction = {};
					currentAction.type = ActionType::Item;
					currentAction.actor = &party[activePlayerIndex];
					currentAction.item = const_cast<ItemData*>(item);
					currentAction.actionId = nextActionId++;
					beginTargeting();
				}
			}
		}
	}
	if (input.wasPressed(InputAction::Cancel)) {
		currentState = CombatState::PlayerTurn;
		itemMenu.reset();
	}
}

void Combat::beginTargeting() {
	buildValidTargets();
	if (currentAction.type == ActionType::Attack || currentAction.type == ActionType::Skill) {
			validTargetIndex = 0;
			for (int i = 0; i < (int)validTargets.size(); ++i) {
				if (dynamic_cast<Enemy*>(validTargets[i])) {
					validTargetIndex = i;
					break;
				}
			}
			currentState = CombatState::SelectingTarget;
	}
	else if (currentAction.type == ActionType::Item) {
		validTargetIndex = 0;
		currentState = CombatState::SelectingTarget;
	}	
	else {
		currentState = CombatState::ChoosingQueuedActions;
	}
}

void Combat::targetCharacter(const InputHandler& input) {
	if (input.wasPressed(InputAction::MenuUp)) {
		validTargetIndex= (validTargetIndex - 1 + (int)validTargets.size()) % (int)validTargets.size();
	} 
	if (input.wasPressed(InputAction::MenuDown)) {
		validTargetIndex = (validTargetIndex + 1) % (int)validTargets.size();
	}
	if (input.wasPressed(InputAction::Confirm)) {
		currentAction.target = validTargets[validTargetIndex];
		// Store a stable id for this target so we can re-resolve it later if
		// the enemies vector gets reallocated or elements move.
		if (currentAction.target) {
			currentAction.targetInstanceId = currentAction.target->getInstanceId();
		}
		
		if (currentAction.type == ActionType::Item && currentAction.item != nullptr) {
			reserveConsumableItem(*currentAction.item);
		}
		actionQueue.push_back(currentAction);
		currentAction = {};
		advanceActivePlayer();
		menu.setLastEnterPressed(true);
	}
	if (input.wasPressed(InputAction::Cancel)) {
		if (currentState == CombatState::ItemMenu) {
			releaseConsumableItemReservation(*currentAction.item);
		} else {
			menu.setLastEscapePressed(true);
		}
		currentAction = {};
		currentState = CombatState::PlayerTurn;
		menu.setLastEscapePressed(true);
	}
}

void Combat::drawTargetPointer(sf::RenderTarget& target) {
	sf::FloatRect bounds = validTargets[validTargetIndex]->getGlobalBounds();
	float x = bounds.left + bounds.width / 2.f - pointerSprite.getGlobalBounds().width / 2.f;
	float y = bounds.top - pointerSprite.getGlobalBounds().height - 4.f;
	pointerSprite.setPosition(x, y);
	target.draw(pointerSprite);
}

void Combat::drawActivePlayerName(sf::RenderTarget& target) {
	sf::Text nameLabel(party[activePlayerIndex].getName(), font, 12);
	nameLabel.setPosition(320.f, 288.f);
	nameLabel.setFillColor(sf::Color::White);
	target.draw(nameLabel);
}

int Combat::randomRange(int min, int max) {
	std::uniform_int_distribution<int> dist(min, max);
	return dist(rng);
}

void Combat::performAttack(QueuedAction& action) {
	Player* player = static_cast<Player*>(action.actor);
	Character* target = action.target;
	float damage = static_cast<float>(player->getAttack());
	damage = randomRange(damage * 0.95f, damage * 1.05f);
	damage = damage * chain.getDamagePercent() / 100;
	int finalDamage = static_cast<int>(std::round(damage));
	target->takeDamage(finalDamage);
	chain.registerHit(action.actionId);
	std::cout << "Chain count: " << chain.getChainCount() << std::endl;
	messageLog.addMessage(player->getName() + " hits the " + TextUtils::lowerFirst(target->getName()) + " for " + std::to_string(finalDamage) + " damage!", sf::Color::Black);

	handleDeath(*target);
}

void Combat::initiateSkill(QueuedAction& action) {
	Player* player = static_cast<Player*>(action.actor);
	Skill* skill = action.skill;
	if (player == nullptr || skill == nullptr || action.target == nullptr) {
		return;
	}
	if (player->getMp() < skill->getMpCost()) {
		messageLog.addMessage("Not enough MP!", sf::Color::Red);
		return;
	}
	player->setMp(player->getMp() - skill->getMpCost());

	if (skill && !skill->getScreenEffectName().empty()) {
		int screenEffectID = triggerScreenEffect(skill->getScreenEffectName());
		if (screenEffectID != -1) {
			pendingSkillActions.push_back({ action, screenEffectID, PendingSkillPhase::ScreenEffect });
			return;
		}
	}


	if (!skill->getAnimationName().empty()) {
		int effectID = triggerSkillEffect(skill->getAnimationName(), *action.target, static_cast<int>(skill->getHits().size()));
		if (effectID != -1) {
			pendingSkillActions.push_back({ action, effectID, PendingSkillPhase::SkillAnimation });
			return;
		}
	}

	resolveSkill(action);
}

void Combat::resolveSkill(QueuedAction& action) {
	Player* player = static_cast<Player*>(action.actor);
	Skill* skill = action.skill;
	Character* target = action.target;
	if (player == nullptr || skill == nullptr || target == nullptr) {
		return;
	}

	//calculateSkillDamage(skill, player, target);
	applySkillHit(skill, player, target);
	handleSteal(skill, player, target);
	handleDeath(*target);
}

void Combat::initiateItem(QueuedAction& action) {
    Player* player = static_cast<Player*>(action.actor);
    const ItemData* item = action.item;
    if (!player || !item || !action.target) return;

    // Validate and reserve now, so the item isn't consumed twice.
    if (item->isConsumable) releaseConsumableItemReservation(*item);

    const ActionTimeline tl = timelineFor(action);
    if (!tl.animationName.empty()) {
        int id = triggerSkillEffect(tl.animationName, *action.target,
                                    std::max<int>(1, tl.hitTimes.size()));
        if (id != -1) {
            pendingSkillActions.push_back({ action, id, PendingSkillPhase::SkillAnimation });
            return;
        }
    }
    performItem(action);   // no animation: resolve instantly
}

void Combat::performItem(QueuedAction& action) {
	Player* player = static_cast<Player*>(action.actor);
	Character* target = action.target;
	const ItemData* item = action.item;

	if (item && item->isConsumable) {
		releaseConsumableItemReservation(*item);
	}

	if (item->isConsumable)
		player->getInventory().removeItem(item->id, 1);

	ItemActionResult result = applyItemEffects(*item, player, target);
	switch (item->type) {
	case ItemType::Damage:
		messageLog.addMessage(player->getName() + " uses " + item->name + " on the " + TextUtils::lowerFirst(target->getName()) + " for " + std::to_string(result.totalDamge) + " damage!", sf::Color::Black);
		break;

	case ItemType::Heal:
		if (result.totalHpRestored > 0)
			messageLog.addMessage(target->getName() + " recovers " + std::to_string(result.totalHpRestored) + " HP!", sf::Color::Black);
		else if (result.totalMpRestored > 0)
			messageLog.addMessage(target->getName() + " recovers " + std::to_string(result.totalMpRestored) + " MP!", sf::Color::Black);
		break;
	}

	handleDeath(*target);
}

void Combat::calculateSkillDamage(Skill* skill, Character* actor, Character* target) {

	int totalDamage = 0;
	std::cout << actor->getName() << std::endl;

	for (auto& hit : skill->getHits()) {
		// Register a skill hit in the chain system. Use the skill pointer as the key so
		// different skills don't chain together mistakenly.
		//chain.registerHit();
		float damage = static_cast<float>(skill->getDamage());

		switch (skill->getType()) {
		case SkillType::Attack: {
			damage = damage * (100.0f + actor->getAttack()) / 100.0f;
			break;
		}
		
		case SkillType::Magic: {
			damage = damage * (100.0f + actor->getMagAttack()) / 100.0f;
			break;
		}

		case SkillType::Steal: {
			damage = static_cast<float>(actor->getAttack());
			break;
		}
		default:
			std::cout << "Invalid type" << std::endl;
			break;

		}
		
		damage = randomRange(damage * 0.95f, damage * 1.05f);
		damage = damage * chain.getDamagePercent() / 100.0f;
		int finalDamage = static_cast<int>(std::round(damage));
		totalDamage += finalDamage;
		target->takeDamage(finalDamage);
		std::cout << "Chain count: " << chain.getChainCount() << std::endl;
		

	}
	messageLog.addMessage(actor->getName() + " uses " + skill->getName() + " on the " + TextUtils::lowerFirst(target->getName()) + " for " + std::to_string(totalDamage) + " damage!", sf::Color::Black);
}

int Combat::applySkillHit(Skill* skill, Character* actor, Character* target) {

	float damage = static_cast<float>(skill->getDamage());

	switch (skill->getType()) {
	case SkillType::Attack: {
		damage = damage * (100.0f + actor->getAttack()) / 100.0f;
		break;
	}
	case SkillType::Magic: {
		damage = damage * (100.0f + actor->getMagAttack()) / 100.0f;
		break;
	}
	case SkillType::Steal: {
		damage = static_cast<float>(actor->getAttack());
		break;
	}
	default:
		std::cout << "Invalid type" << std::endl;
		break;
	}

	damage = randomRange(static_cast<int>(damage * 0.95f), static_cast<int>(damage * 1.05f));
	damage = damage * chain.getDamagePercent() / 100.0f;
	const int finalDamage = static_cast<int>(std::round(damage));
	target->takeDamage(finalDamage);
	return finalDamage;
}

ItemActionResult Combat::applyItemEffects(const ItemData& item, Character* actor, Character* target) {
	ItemActionResult result;
	for (const auto& effect : item.effects) {
		if (effect.type == ItemEffectType::Damage) {
			float damage = static_cast<float>(effect.power);
			damage = randomRange(static_cast<int>(damage * 0.95f), static_cast<int>(damage * 1.05f));
			damage = damage * chain.getDamagePercent() / 100.0f;
			int finalDamage = static_cast<int>(std::round(damage));
			target->takeDamage(finalDamage);
			result.totalDamge += finalDamage;
		}
		else if (effect.type == ItemEffectType::Heal) {
			if (effect.targetAttribute == Attribute::HP) {
				target->setHp(std::min(target->getHp() + effect.power, target->getMaxHp()));
				result.totalHpRestored += effect.power;
			}
			else if (effect.targetAttribute == Attribute::MP) {
				target->setMp(std::min(target->getMp() + effect.power, target->getMaxMp()));
				result.totalMpRestored += effect.power;
			}
		}
		else if (effect.type == ItemEffectType::StatusHeal) {
			// Implement status healing logic here
		}
		else if (effect.type == ItemEffectType::Buff) {
			// Implement buff logic here
		}
		return result;
	}
}

int Combat::applyItemHit(const ItemData& item, Character* actor, Character* target) {
	int total = 0;

	ItemUseResult result;

	for (const auto& e : item.effects) {
		if (e.type != ItemEffectType::Damage) continue;
		if (e.power <= 0) continue;
		float damage = static_cast<float>(e.power);
		damage = randomRange(static_cast<int>(damage * 0.95f), static_cast<int>(damage * 1.05f));
		damage = damage * chain.getDamagePercent() / 100.0f;
		int finalDamage = static_cast<int>(std::round(damage));
		ItemSystem::handleDamageItem(e, *actor, *target, finalDamage, result);
		total += finalDamage;
	}
	return total;
}

void Combat::handleSteal(Skill* skill, Character* actor, Character* target) {
	if (skill->getType() != SkillType::Steal) {
		return;
	}
	StealResult result = skill->useSteal(*actor, *target, rng);
	switch (result.result) {
	case StealResult::Result::Success: {
		const ItemData* stolenItem = ItemDatabase::getItemByID(result.stolenItemID);
		if (stolenItem) {
			messageLog.addMessage(actor->getName() + " successfully stole a " + stolenItem->name + " from " + target->getName() + "!", sf::Color::Black);
		} else {
			messageLog.addMessage(actor->getName() + " successfully stole an unknown item from " + target->getName() + "!", sf::Color::Black);
		}
		break;
	}
	case StealResult::Result::Failed:
		messageLog.addMessage(target->getName() + " thwarted the steal.", sf::Color::Black);
		break;
	case StealResult::Result::NoItems:
		messageLog.addMessage("There was nothing to steal.", sf::Color::Black);
		break;
	default:
		break;
	}
}

void Combat::executeAction(QueuedAction& action)
{
	switch (action.type)
	{
	case ActionType::Attack:
		performAttack(action);
		break;

	case ActionType::Skill:
		initiateSkill(action);
		break;

	case ActionType::Item:
		performItem(action);
		break;

	case ActionType::Defend:
		//performDefend(action);
		break;

	default:
		break;
	}
}

void Combat::handleQueuedActionMenu(const InputHandler& input) {

	if (input.wasPressed(InputAction::MenuUp)) {
		queuedActionMenu.moveUp();
	}
	if (input.wasPressed(InputAction::MenuDown)) {
		queuedActionMenu.moveDown();
	}
	if (input.wasPressed(InputAction::Confirm)) {
		int selectedIndex = queuedActionMenu.getSelectedIndex();
		if (selectedIndex >= 0 && selectedIndex < actionQueue.size()) {
			// Ensure target pointer is resolved to a current enemy object. The enemies
			// vector may have been reallocated/moved since the action was queued, so
			// prefer resolving by the stored instance id if available.
			if ((actionQueue[selectedIndex].target == nullptr || actionQueue[selectedIndex].target->getInstanceId() != actionQueue[selectedIndex].targetInstanceId) &&
				actionQueue[selectedIndex].targetInstanceId >= 0) {
				for (auto& enemy : enemies) {
					if (enemy.getInstanceId() == actionQueue[selectedIndex].targetInstanceId) {
						actionQueue[selectedIndex].target = &enemy;
						break;
					}
				}
			}

			if (actionQueue[selectedIndex].target == nullptr || !actionQueue[selectedIndex].target->isAlive()) {
				for (auto& enemy : enemies) {
					if (enemy.isAlive()) {
						actionQueue[selectedIndex].target = &enemy;
						break;
					}
				}
			}
			executeAction(actionQueue[selectedIndex]);
			actionQueue.erase(actionQueue.begin() + selectedIndex);
			queuedActionMenu.populate(actionQueue);
		}
	}

	if (currentState == CombatState::Victory || currentState == CombatState::Defeat) {
		actionQueue.clear();
		queuedConsumableCounts.clear();
		queuedActionMenu.reset();
		return;
	}

	if (actionQueue.empty() && pendingSkillActions.empty()) {
		queuedConsumableCounts.clear();
		eraseDeadEnemies();
		resetEnemyIndex();
		currentState = CombatState::PlayerAnimation;
		queuedActionMenu.reset();
	}
}


void Combat::advanceActivePlayer() {
	playerActed[activePlayerIndex] = true;

	for (int i = 1; i <= (int)party.size(); i++) {
		int next = (activePlayerIndex + i) % (int)party.size();
		if (!playerActed[next]) {
			activePlayerIndex = next;
			menu.reset();
			itemMenu.reset();
			currentState = CombatState::PlayerTurn;
			return;
		}
	}

	playerActed.assign(party.size(), false);
	activePlayerIndex = 0;
	menu.reset();
	itemMenu.reset();
	queuedActionMenu.populate(actionQueue);
	currentState = CombatState::ChoosingQueuedActions;
}

void Combat::handleEnemyTurn() {

	for (auto& enemy : enemies) {
		int randomPlayerIndex = randomRange(0, (int)party.size() - 1);
		
		if (enemy.isAlive()) {
			party[randomPlayerIndex].takeDamage(enemy.getAttack());
			
			for (auto& player : party) {
				if (player.getHp() <= 0) player.setHp(0);
			}

			messageLog.addMessage("The " + enemy.getName() + " hits " + party[randomPlayerIndex].getName() + " for " + std::to_string(enemy.getAttack()) + " damage!", sf::Color::Black);
			messageLog.addMessage(party[randomPlayerIndex].getName() + " HP: " + std::to_string(party[randomPlayerIndex].getHp()) + "/" + std::to_string(party[randomPlayerIndex].getMaxHp()), sf::Color::Black);
		}
	}

	currentState = CombatState::EnemyAnimation;
}

void Combat::updateAnimations(float dt) {
	for (auto& anim : activeAnimations)
		anim.elapsedTime += dt;

	activeAnimations.erase(
		std::remove_if(activeAnimations.begin(), activeAnimations.end(),
			[](const ActiveAnimation& a) { return a.elapsedTime >= a.duration; }),
		activeAnimations.end());
	
}

bool Combat::loadEffectAnimation(const std::string& animationName) {
	if (effectAssets.count(animationName)) {
		return true;
	}

	AnimationAsset asset;
	if (!AnimationLoader::loadAssetFromFile("animations.json", animationName, asset)) {
		return false;
	}

	sf::Texture texture;
	if (!texture.loadFromFile(asset.texturePath)) {
		return false;
	}

	effectTextures[animationName] = std::move(texture);
	effectAssets[animationName] = std::move(asset);
	return true;
}

int Combat::triggerEffect(const std::string& animationName, Character* caster, Character* target, int instanceCount) {
	if (!loadEffectAnimation(animationName)) {
		return -1;
	}

	const AnimationAsset& asset = effectAssets[animationName];
	const auto clipIt = asset.clips.find("cast");
	if (clipIt == asset.clips.end()) {
		return -1;
	}
	const AnimationClip& clip = clipIt->second;

	sf::Vector2f anchorCenter{ 0.f, 0.f };
	if (clip.anchor == EffectAnchor::Target && target) {
		const sf::FloatRect targetBounds = target->getGlobalBounds();
		anchorCenter = sf::Vector2f(targetBounds.left + targetBounds.width / 2.f, targetBounds.top + targetBounds.height / 2.f);
	} else if (clip.anchor == EffectAnchor::Caster && caster) {
		const sf::FloatRect casterBounds = caster->getGlobalBounds();
		anchorCenter = sf::Vector2f(casterBounds.left + casterBounds.width / 2.f, casterBounds.top + casterBounds.height / 2.f);
	}

	const int effectID = nextEffectID++;
	const float staggerInterval = 0.12f; // rapid succession delay between each drop
	const int spreadRadius = 8; // horizontal jitter so multiple drops don't stack in a straight line

	for (int i = 0; i < instanceCount; ++i) {
		CombatVisualEffect effect;
		effect.effectID = effectID;
		// copy the clip into the animation (frames & loop)
		effect.anchor = clip.anchor;
		effect.animation.setAnimation(clip);
		effect.sprite.setTexture(effectTextures[animationName], true);
		effect.sprite.setTextureRect(effect.animation.getCurrentFrame());
		// determine origin based on clip metadata if present
		const sf::IntRect currentRect = effect.animation.getCurrentFrame();

		if (clip.anchor == EffectAnchor::Screen) {
			effect.dropDuration = clip.displayDuration > 0.0f ? clip.displayDuration : 0.2f;
			effect.startPosition = effect.targetPosition = { 0.f, 0.f };
		} else {
		if (clip.originX >= 0.0f && clip.originY >= 0.0f) {
			effect.sprite.setOrigin(clip.originX, clip.originY);
		} else {
			effect.sprite.setOrigin(currentRect.width / 2.f, currentRect.height / 2.f);
		}

		const float offsetX = instanceCount > 1 ? static_cast<float>(randomRange(-spreadRadius, spreadRadius)) : 0.f;
		effect.targetPosition = { anchorCenter.x + offsetX, anchorCenter.y };

		if (clip.instant) {
			// draw immediately at target and disappear after displayDuration
			effect.startPosition = effect.targetPosition;
			effect.dropDuration = clip.displayDuration > 0.0f ? clip.displayDuration : 0.08f;
		} else {
			effect.startPosition = { effect.targetPosition.x - 200.f, effect.targetPosition.y - 200.f };
			effect.dropDuration = 0.7f;
		}
			effect.sprite.setPosition(effect.startPosition);
	}
		effect.elapsedTime = 0.f;
		effect.delay = i * staggerInterval;

		skillEffects.push_back(std::move(effect));
	}

	return effectID;
}

int Combat::triggerSkillEffect(const std::string& animationName, Character& target, int instanceCount) {
	// target should be passed as the target parameter to triggerEffect (caster == nullptr)
	return triggerEffect(animationName, nullptr, &target, instanceCount);
}

int Combat::triggerScreenEffect(const std::string& animationName) {
	return triggerEffect(animationName, nullptr, nullptr, 1);
}

ActionTimeline Combat::timelineFor(const QueuedAction& action) {
	if (action.type == ActionType::Skill && action.skill) {
		return { action.skill->getAnimationName(), action.skill->getHitTimes() };
	}

	if (action.type == ActionType::Item && action.item) {
		return { action.item->animationName, ItemSystem::getHitTimes(*action.item) };

	}
	return {};
}

bool Combat::animationFinished(int effectID) const {
	for (const auto& effect : skillEffects) {
		if (effect.effectID == effectID) {
			return false;
		}
	}
	return true;
}

void Combat::updateSkillEffect(float dt)
{
	for (auto& effect : skillEffects)
	{
		if (effect.delay > 0.f)
		{
			effect.delay -= dt;
			continue;
		}

		effect.animation.update(dt);
		effect.sprite.setTextureRect(effect.animation.getCurrentFrame());
		effect.elapsedTime += dt;

		if (effect.anchor != EffectAnchor::Screen)
		{
			const float t =
				std::min(effect.elapsedTime / effect.dropDuration, 1.0f);

			effect.sprite.setPosition(
				effect.startPosition.x +
				(effect.targetPosition.x - effect.startPosition.x) * t,

				effect.startPosition.y +
				(effect.targetPosition.y - effect.startPosition.y) * t
			);
		}
	}

	std::erase_if(skillEffects, [](const CombatVisualEffect& e)
		{
			return e.delay <= 0.f &&
				e.elapsedTime >= e.dropDuration;
		});
}
	
void Combat::updatePendingSkills(float dt)
{
	if (pendingSkillActions.empty())
		return;

	for (int i = static_cast<int>(pendingSkillActions.size()) - 1; i >= 0; --i)
	{
		PendingSkillAction& pending = pendingSkillActions[i];

		Skill* skill = pending.action.skill;

		if (!skill)
		{
			pendingSkillActions.erase(pendingSkillActions.begin() + i);
			continue;
		}

		// ------------------------------------------------------------
		// SCREEN EFFECT
		// ------------------------------------------------------------
		// Wait until the initial screen effect finishes.
		// Then start the actual skill animation.
		// ------------------------------------------------------------
		if (pending.phase == PendingSkillPhase::ScreenEffect)
		{
			if (!animationFinished(pending.effectID))
				continue;

			if (!skill->getAnimationName().empty())
			{
				// Resolve the intended target using its instance ID.
				Character* target = nullptr;

				if (pending.action.targetInstanceId >= 0)
				{
					for (auto& enemy : enemies)
					{
						if (enemy.getInstanceId() ==
							pending.action.targetInstanceId)
						{
							target = &enemy;
							break;
						} 
					}
				}

				// If the original target is still valid, use it.
				if (!target &&
					pending.action.target != nullptr &&
					pending.action.target->isAlive())
				{
					target = pending.action.target;
				}

				if (target)
				{
					int skillEffectID = triggerSkillEffect(
						skill->getAnimationName(),
						*target,
						static_cast<int>(skill->getHits().size()));

					if (skillEffectID != -1)
					{
						pending.effectID = skillEffectID;
						pending.phase = PendingSkillPhase::SkillAnimation;

						// IMPORTANT:
						// The skill timer starts when the actual
						// skill animation starts.
						pending.elapsedTime = 0.f;
						pending.appliedHits = 0;
						pending.totalDamage = 0;

						// Keep the resolved target.
						pending.action.target = target;

						continue;
					}
				}
			}

			// No skill animation exists, so resolve immediately.
			resolveSkill(pending.action);

			pendingSkillActions.erase(
				pendingSkillActions.begin() + i);

			continue;
		}


		// ------------------------------------------------------------
		// SKILL ANIMATION
		// ------------------------------------------------------------

		pending.elapsedTime += dt;

		const auto& hitTimes = skill->getHitTimes();

		// Apply every hit whose scheduled time has been reached.
		//
		// The while loop is important because one frame could potentially
		// advance past more than one hit time.
		//
		// Example:
		// hitTimes = { 0.2f, 0.4f }
		//
		// If dt causes elapsedTime to jump from 0.1 -> 0.45,
		// BOTH hits need to be applied this frame.
		// ------------------------------------------------------------
		while (pending.appliedHits <
			static_cast<int>(hitTimes.size()) &&
			pending.elapsedTime >=
			hitTimes[pending.appliedHits])
		{
			Character* target = pending.action.target;

			
			if (target)
			{
				chain.registerHit(pending.action.actionId);
				int damage = (pending.action.type == ActionType::Item)
    ? applyItemHit(*pending.action.item, pending.action.actor, target)
    : applySkillHit(pending.action.skill, pending.action.actor, target);
				pending.totalDamage += damage;
			}

			// Whether the hit landed or not, advance to the next
			// scheduled hit so the skill doesn't get stuck.
			++pending.appliedHits;
		}


		// ------------------------------------------------------------
		// WAIT FOR SKILL ANIMATION TO FINISH
		// ------------------------------------------------------------

		// Ensure both the visual effect has finished and all scheduled
		// timed hits have been applied before finalizing the pending skill.
		const auto& hitTimesRef = skill->getHitTimes();
		const bool allHitsApplied = pending.appliedHits >= static_cast<int>(hitTimesRef.size());

		if (!animationFinished(pending.effectID) || !allHitsApplied)
			continue;


		// ------------------------------------------------------------
		// FINALIZE SKILL
		// ------------------------------------------------------------

		Character* target = pending.action.target;

		// Resolve the target one final time using its stable ID.
		if (pending.action.targetInstanceId >= 0)
		{
			target = nullptr;

			for (auto& enemy : enemies)
			{
				if (enemy.getInstanceId() ==
					pending.action.targetInstanceId)
				{
					target = &enemy;
					break;
				}
			}
		}

		if (pending.appliedHits > 0 && target)
		{
			Character* actor = pending.action.actor;

			messageLog.addMessage(
				actor->getName() +
				" uses " +
				skill->getName() +
				" on the " +
				TextUtils::lowerFirst(target->getName()) +
				" for " +
				std::to_string(pending.totalDamage) +
				" damage!",
				sf::Color::Black
			);

			handleSteal(skill, actor, target);
			handleDeath(*target);
		}
		else if (pending.appliedHits == 0)
		{
			// Skills with no timed hits use the normal skill resolution.
			resolveSkill(pending.action);
		}

		// Remove this pending skill.
		pendingSkillActions.erase(
			pendingSkillActions.begin() + i);
	}
}

void Combat::drawSkillEffect(sf::RenderTarget& target) {
    for (auto& effect : skillEffects) {
        if (effect.delay > 0.f) continue;

		if (effect.anchor == EffectAnchor::Screen) {
			// Use the current frame size (texture rect) when computing origin and scale.
			// The texture may be an atlas, and using the full texture size will cause
			// the visible rect (single frame) to cover only a portion of the view.
			const sf::IntRect rect = effect.animation.getCurrentFrame();
			const sf::Vector2f rectSize(static_cast<float>(rect.width), static_cast<float>(rect.height));
			const sf::View& view = target.getView();

			if (rect.width > 0 && rect.height > 0) {
				effect.sprite.setOrigin(rectSize.x / 2.f, rectSize.y / 2.f);
				effect.sprite.setPosition(view.getCenter());
				effect.sprite.setScale(view.getSize().x / rectSize.x, view.getSize().y / rectSize.y);
			} else {
				// Fallback to whole texture size if frame rect is invalid
				const sf::Vector2u textureSize = effect.sprite.getTexture()->getSize();
				effect.sprite.setOrigin(textureSize.x / 2.f, textureSize.y / 2.f);
				effect.sprite.setPosition(view.getCenter());
				if (textureSize.x > 0 && textureSize.y > 0)
					effect.sprite.setScale(view.getSize().x / textureSize.x, view.getSize().y / textureSize.y);
			}

			const float t = effect.dropDuration > 0.f ? std::min(effect.elapsedTime / effect.dropDuration, 1.0f) : 1.0f;
			sf::Color c = effect.sprite.getColor();
			c.a = static_cast<sf::Uint8>(255.f * (1.f - t));
			effect.sprite.setColor(c);
		}

        target.draw(effect.sprite);
    }
}

bool Combat::isVictoryDisplayComplete() { 
	if (victoryDelayTimer >= 1.0f) {
		victoryDelayTimer = 0.f;
		victoryDelayActive = false;
		return true;
	}
	return false;
}

void Combat::updatePlayerAnimation(float dt) {
	if (currentState == CombatState::PlayerAnimation) {
		animationTimer += dt;
	}

	if (animationTimer >= 3.0f) {
		animationTimer = 0.f;
		currentState = CombatState::EnemyTurn;
	}

}

void Combat::updateEnemyAnimation(float dt) {
	if (currentState == CombatState::EnemyAnimation) {
		animationTimer += dt;
	}

	if (animationTimer >= 3.0f) {
		currentState = CombatState::PlayerTurn;
		animationTimer = 0.f;
	}


}

const EnemyData* Combat::getEnemyData(const std::string& enemyID) const {

	if (enemyID == "Knight") return &knight;
	if (enemyID == "Bat") return &bat;
	if (enemyID == "Mandaro") return &mandaro;
	if (enemyID == "Snake") return &snake;

	return nullptr;
}

std::vector<EncounterEntry> Combat::makeRandomEncounter(const SpawnPool* spawnPool) {
	std::vector<EncounterEntry> encounter;

	if (!spawnPool || spawnPool->enemies.empty()) {
		return encounter;
	}

	std::vector<int> weights;
	for (const auto& enemy : spawnPool->enemies) {
		weights.push_back(enemy.weight);
	}

	std::discrete_distribution<> distribution(weights.begin(), weights.end());
	int numEnemies = randomRange(1, 3);
	
	for (int i = 0; i < numEnemies; ++i) {
		int selectedIndex = distribution(rng);
		const std::string& enemyID = spawnPool->enemies[selectedIndex].enemyID;
		const EnemyData* data = getEnemyData(enemyID);
		encounter.push_back({ data, 1});
	}

	return encounter;
}

void Combat::handleDeath(Character& character) {
	if (character.getHp() > 0) return;
	
		character.setHp(0);

		if (Enemy* enemy = dynamic_cast<Enemy*>(&character)) {
			messageLog.addMessage(party[activePlayerIndex].getName() + " defeated the " + enemy->getName() + " and gained " + std::to_string(enemy->getExpValue()) + " experience points!", sf::Color::Blue);
			for (auto& player : party) {
				player.addExp(enemy->getExpValue());
			}
		}

		for (auto& enemy : enemies) {
			if (enemy.isAlive()) {
				return;
			}
		}
		currentState = CombatState::Victory;
	}

void Combat::eraseDeadEnemies() {

	std::erase_if(enemies, [](const auto& enemy) {
		return enemy.getHp() <= 0;
	});
}


CombatMenu::CombatMenu() {
	// Use base Menu font and set default position/spacing for this menu
	setPosition(320.f, 300.f);
	setOptionSpacing(12.f);

	std::vector<std::string> options = { "Attack", "Skill", "Item", "Defend" };

	for (int i = 0; i < options.size(); i++) {
		sf::Text text(options[i], font, 12);
		text.setPosition(menuX, menuY + (i * optionSpacing));
		text.setFillColor(sf::Color::Black);
		optionTexts.push_back(text);
	}
}

void CombatMenu::draw(sf::RenderTarget& target) {
	for (int i = 0; i < optionTexts.size(); i++) {
		if (i == selectedIndex) {
			optionTexts[i].setFillColor(sf::Color::White);
		}
		else {
			optionTexts[i].setFillColor(sf::Color::Black);
		}
		target.draw(optionTexts[i]);
	}
}

CombatMenu::MenuOption CombatMenu::getSelectedOption() {
	return static_cast<MenuOption>(selectedIndex);
}


QueuedActionMenu::QueuedActionMenu() {
	// Use base Menu font and set default position/spacing for this menu
	setPosition(320.f, 300.f);
	setOptionSpacing(12.f);
}

void QueuedActionMenu::populate(const std::vector<QueuedAction>& actions) {
	optionTexts.clear();
	for (const auto& action : actions) {
		std::string actionName;
		switch (action.type) {
		case ActionType::Attack:
			actionName = action.actor->getName() + ": Attack";
			break;
		case ActionType::Skill:
			actionName = action.actor->getName() + ": " + action.skill->getName();
			break;
		case ActionType::Item:
			actionName = action.actor->getName() + ": Item";
			break;
		case ActionType::Defend:
			actionName = action.actor->getName() + ": Defend";
			break;
		default:
			actionName = "Unknown";
			break;
		}
		sf::Text text(actionName, font, 12);
		text.setPosition(menuX, menuY + optionTexts.size() * optionSpacing);
		text.setFillColor(sf::Color::Black);
		optionTexts.push_back(text);
	}
	selectedIndex = 0;
}

void QueuedActionMenu::draw(sf::RenderTarget& target) {
	for (int i = 0; i < static_cast<int>(optionTexts.size()); i++) {
		optionTexts[i].setFillColor(i == selectedIndex ? sf::Color::White : sf::Color::Black);
		target.draw(optionTexts[i]);
	}
}

void Combat::resetEnemyIndex() {
	activeEnemyIndex = 0;
}

int Combat::getQueuedConsumableCount(ItemID itemID) const {
	auto it = queuedConsumableCounts.find(itemID);
	if (it == queuedConsumableCounts.end()) {
		return 0;
	}
	return it->second;
}

bool Combat::canQueueConsumableItem(const ItemData& item, const Inventory& inventory) const {
	if (!item.isConsumable) {
		return true;
	}
	const int ownedCount = inventory.getQuantity(item.id);
	const int queuedCount = getQueuedConsumableCount(item.id);
	return ownedCount - queuedCount > 0;
}

void Combat::reserveConsumableItem(const ItemData& item) {
	if (!item.isConsumable) {
		return;
	}
	queuedConsumableCounts[item.id]++;
}

void Combat::releaseConsumableItemReservation(const ItemData& item) {
	if (!item.isConsumable) {
		return;
	}
	auto it = queuedConsumableCounts.find(item.id);
	if (it == queuedConsumableCounts.end()) {
		return;
	}
	it->second--;
	if (it->second <= 0) {
		queuedConsumableCounts.erase(it);
	}
}

