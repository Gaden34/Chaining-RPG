#include <nlohmann/json.hpp>
#include <iostream>
#include <fstream>
#include "map.h"

using json = nlohmann::json;


Map::Map(MapData& data) : id(data.id), darkenOutside(data.darkenOutside), type(data.type), worldPosition(data.worldPosition), transitions(data.transitions) {
	texture.loadFromFile("assets/" + data.texturePath + ".png");
	backgroundSprite.setTexture(texture, true);
	foregroundSprite.setTexture(texture, true);

	backgroundSprite.setTextureRect(sf::IntRect({ 0, 0 }, { 960, 640 }));
	foregroundSprite.setTextureRect(sf::IntRect({ 960, 0 }, { 960, 640 }));

	backgroundSprite.setPosition(worldPosition);
	foregroundSprite.setPosition(worldPosition);

	collisionMap.loadFromFile("assets/" + data.collisionMapPath + ".png");

	std::cout << "Collision map loaded for: " << id << " - " << collisionMap.getSize().x << "x" << collisionMap.getSize().y << std::endl;

}

void Map::drawBackground(sf::RenderTarget& target) {
	target.draw(backgroundSprite);
}

void Map::drawForeground(sf::RenderTarget& target) {
	if (texture.getSize().x <= 960)
		return;

	target.draw(foregroundSprite);
}

void Map::setTexture(std::string t) {
	texture.loadFromFile("assets/" + t + ".png");
	backgroundSprite.setTexture(texture, true);
	foregroundSprite.setTexture(texture, true);
}

void Map::setCollisionMap(std::string t) {
	std::string path = "assets/" + t + ".png";

	if (!collisionMap.loadFromFile(path))
		std::cerr << "Failed to load collision map: " << path << std::endl;
}

bool Map::isBlocked(int x, int y) const {
	if (x < 0 || y < 0 || x >= static_cast<int>(collisionMap.getSize().x) || y >= static_cast<int>(collisionMap.getSize().y)) {
		return false;
	}
	
	return collisionMap.getPixel(x, y) == sf::Color::Red;

	std::cout << "Collision map loaded: " << collisionMap.getSize().x << "x" << collisionMap.getSize().y << std::endl;
}

MapTransition* Map::getTransitionAtPosition(const sf::FloatRect& currentBounds, const sf::FloatRect& previousBounds, const std::optional<TransitionDirection>& horizontal, const std::optional<TransitionDirection>& vertical) {
	for (auto& transition : transitions) {
		if (horizontal && canTriggerTransition(currentBounds, previousBounds, transition, *horizontal)) {
			return &transition;
		}
		if (vertical && canTriggerTransition(currentBounds, previousBounds, transition, *vertical)) {
			return &transition;
		}
	}
	return nullptr;
}

bool Map::canTriggerTransition(const sf::FloatRect& currentFeet, const sf::FloatRect& previousFeet, const MapTransition& transition, TransitionDirection direction) const {
	if (!previousFeet.intersects(transition.trigger)) return false;

	if (transition.direction != direction) return false;


	CollisionBoxCorners currentCorners = getCollisionBoxCorners(currentFeet);
	CollisionBoxCorners previousCorners = getCollisionBoxCorners(previousFeet);

	switch (transition.direction) {
	case TransitionDirection::Up:
		if (transition.direction != direction) return false;
		if (currentCorners.topLeft.intersects(transition.trigger) || currentCorners.topRight.intersects(transition.trigger)) return false;
		return previousCorners.topLeft.intersects(transition.trigger) && previousCorners.topRight.intersects(transition.trigger);
	case TransitionDirection::Down:
		if (transition.direction != direction) return false;
		if (currentCorners.bottomLeft.intersects(transition.trigger) || currentCorners.bottomRight.intersects(transition.trigger)) return false;
		return previousCorners.bottomLeft.intersects(transition.trigger) && previousCorners.bottomRight.intersects(transition.trigger);
	case TransitionDirection::Left:
		if (transition.direction != direction) return false;
		if (currentCorners.topLeft.intersects(transition.trigger) || currentCorners.bottomLeft.intersects(transition.trigger)) return false;
		return previousCorners.topLeft.intersects(transition.trigger) && previousCorners.bottomLeft.intersects(transition.trigger);
	case TransitionDirection::Right:
		if (transition.direction != direction) return false;
		if (currentCorners.topRight.intersects(transition.trigger) || currentCorners.bottomRight.intersects(transition.trigger)) return false;
		return previousCorners.topRight.intersects(transition.trigger) && previousCorners.bottomRight.intersects(transition.trigger);
	}
	return false;
}


std::vector<MapTransition> Map::loadTransitionsFromJson(const std::string& mapId, const std::string& filePath) {
	std::ifstream file(filePath);
	if (!file.is_open()) {
		std::cerr << "Failed to open maps JSON: " << filePath << std::endl;
		return {};
	}

	json data;
	try { 
		file >> data; 
	}
	catch (const std::exception& e) {
		std::cerr << "Failed to parse maps JSON: " << e.what() << std::endl;
		return {};
	}

	for (const auto& mapJson : data["maps"]) {
		if (mapJson.value("id", "") != mapId)
			continue;
		
		std::vector<MapTransition> transitions;
		for (const auto& t : mapJson["transitions"]) {
			MapTransition transition;
			const auto& trig = t["trigger"];
			transition.trigger = sf::FloatRect(
				trig.value("x", 0.f),
				trig.value("y", 0.f),
				trig.value("w", 0.f),
				trig.value("h", 0.f)
			);
			transition.targetMapID = t.value("targetMapID", "");

			transition.direction = stringToDirection(t.value("direction", ""));

			if (t.contains("spawnPosition")) {
				transition.spawnPosition = sf::Vector2f(
					t["spawnPosition"].value("x", 0.f),
					t["spawnPosition"].value("y", 0.f)
				);
			}

			transitions.push_back(transition);
		}
		return transitions;
	}

	std::cerr << "Map id '" << mapId << "' not found in " << filePath << std::endl;
	return {};
}

TransitionDirection stringToDirection(const std::string& str) {
	if (str == "Up") return TransitionDirection::Up;
	if (str == "Down") return TransitionDirection::Down;
	if (str == "Left") return TransitionDirection::Left;
	if (str == "Right") return TransitionDirection::Right;
	return TransitionDirection::Up; // Default value
}

CollisionBoxCorners getCollisionBoxCorners(const sf::FloatRect& rect) {
	CollisionBoxCorners corners;
	corners.topLeft = sf::FloatRect(rect.left, rect.top, 1.f, 1.f);
	corners.topRight = sf::FloatRect(rect.left + rect.width, rect.top, 1.f, 1.f);
	corners.bottomLeft = sf::FloatRect(rect.left, rect.top + rect.height, 1.f, 1.f);
	corners.bottomRight = sf::FloatRect(rect.left + rect.width, rect.top + rect.height, 1.f, 1.f);
	return corners;
}

bool Map::containsWorldPosition(sf::Vector2f position) const {
	sf::Vector2u size = collisionMap.getSize();

	return position.x >= worldPosition.x && 
		position.y >= worldPosition.y &&
		position.x < worldPosition.x + size.x &&
		position.y < worldPosition.y + size.y;
}