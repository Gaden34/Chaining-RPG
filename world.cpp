#include <nlohmann/json.hpp>
#include <iostream>
#include <fstream>
#include "world.h"


using json = nlohmann::json;

void World::drawBackground(sf::RenderTarget& target) {
	for (auto& map : loadedMaps) {
		if (drawExteriorDarkened && map.get() != currentMap) {
			map->getBackgroundSprite().setColor(sf::Color(26, 26, 26));
		}
		else {
			map->getBackgroundSprite().setColor(sf::Color(255, 255, 255));
		}
		map->drawBackground(target);
	}
}

void World::drawForeground(sf::RenderTarget& target) {
	for (auto& map : loadedMaps) {
		if (drawExteriorDarkened && map.get() != currentMap) {
			map->getForegroundSprite().setColor(sf::Color(26, 26, 26));
		}
		else {
			map->getForegroundSprite().setColor(sf::Color(255, 255, 255));
		}
		map->drawForeground(target);
	}
}

void World::loadMapData() {
	std::ifstream file("maps.json");
	if (!file.is_open()) {
		std::cerr << "Failed to open maps JSON: maps.json" << std::endl;
		return;
	}
	json data;
	file >> data;
	for (const auto& mapJson : data["maps"]) {
		MapData mapData;
		mapData.id = mapJson.value("id", "");
		mapData.texturePath = mapJson.value("texture", "");
		mapData.collisionMapPath = mapJson.value("collisionMap", "");
		mapData.darkenOutside = mapJson.value("darkenOutside", false);
		mapData.type = mapJson.value("type", "Exterior") == "Interior" ? MapType::Interior : MapType::Exterior;
		if (mapJson.contains("worldPosition")) {
			mapData.worldPosition = sf::Vector2f(
				mapJson["worldPosition"].value("x", 0.f),
				mapJson["worldPosition"].value("y", 0.f)
			);
		}
		if (mapJson.contains("transitions")) {
			mapData.transitions = Map::loadTransitionsFromJson(mapData.id, "maps.json");
		}
		mapDefinitions[mapData.id] = mapData;
		std::cout << mapData.id << " loaded." << std::endl;
	}

	std::cout << "Total map definitions loaded: " << mapDefinitions.size() << std::endl;
}

void World::loadMap(const std::string& mapID) {
	std::cout << "World address: " << this << std::endl;
	std::cout << "\nloadMap called with: " << mapID << std::endl;
	if (isMapLoaded(mapID)) {
		std::cout << "Map is already loaded: " << mapID << std::endl;
		return;
	}

	auto it = mapDefinitions.find(mapID);

	if (it == mapDefinitions.end()) {
		std::cout << "Map ID NOT FOUND in mapDefinitions: " << mapID << std::endl;
		return;
	}

	std::cout << "Map found in mapDefinitions: " << mapID << std::endl;

	MapData mapData = it->second;

	drawExteriorDarkened = mapData.darkenOutside;

	loadedMaps.push_back(std::make_unique<Map>(mapData));

	std::cout << "Loaded map: " << mapID << std::endl;
	std::cout << "Loaded maps: " << loadedMaps.size() << std::endl;
	std::cout << "Position: "
		<< mapData.worldPosition.x << ", "
		<< mapData.worldPosition.y << std::endl;
}

std::vector<std::unique_ptr<Map>>& World::getLoadedMaps() {
	return loadedMaps;
}

void World::updateMapLoading(const sf::FloatRect& cameraBounds) {
	if (worldMode == WorldMode::Interior) {
		return;
	}
	float buffer = 200.f;

	sf::FloatRect loadingBounds(
		cameraBounds.left - buffer,
		cameraBounds.top - buffer,
		cameraBounds.width + buffer,
		cameraBounds.height + buffer
	);

	for (const auto& [mapID, mapData] : mapDefinitions) {
		if (mapData.type != MapType::Exterior)
			continue;

		sf::FloatRect mapBounds(
			mapData.worldPosition,
			sf::Vector2f(960.f, 640.f)
		);

		if (loadingBounds.intersects(mapBounds)) {
			if (!isMapLoaded(mapID)) {
				loadMap(mapID);
			}
		}
		else {
			if (isMapLoaded(mapID) && mapID != currentMapID) {
				unloadMap(mapID);
			}
		}
	}
}

void World::unloadMap(const std::string& mapID) {
	for (auto it = loadedMaps.begin(); it != loadedMaps.end(); ++it) {
		if ((*it)->getID() == mapID) {
			std::cout << "Unloading map: " << (*it)->getID() << std::endl;
			loadedMaps.erase(it);
			return;
		}
	}
}

void World::setCurrentMap(const std::string& mapID) {
	std::cout << "loadedMaps size inside setCurrentMap: "
		<< loadedMaps.size() << std::endl;
	std::cout << "World address: " << this << std::endl;
	std::cout << "Attempting to set current map to: " << mapID << std::endl;
	std::cout << "Currently loaded maps:" << std::endl;
	currentMapID = mapID;

	for (const auto& map : loadedMaps) {
		if (map->getID() == mapID) {
			currentMap = map.get();

			if (currentMap->getType() == MapType::Interior) {
				worldMode = WorldMode::Interior;
				std::cout << "World mode set to Interior." << std::endl;
			}
			else {
				worldMode = WorldMode::Exterior;
				std::cout << "World mode set to Exterior." << std::endl;
			}
			break;
		}
	}
}

bool World::isMapLoaded(const std::string& mapID) const {
	for (const auto& map : loadedMaps) {
		if (map->getID() == mapID) {
			return true;
		}
	}
	return false;
}

Map* World::getMapAtPosition(sf::Vector2f position) const {
	for (auto& map : loadedMaps) {
		if (map->containsWorldPosition(position)) {
			return map.get();
		}
	}
	return nullptr;
}

bool World::isBlocked(sf::Vector2f position) const {
	for (const auto& map : loadedMaps) {
		if (map->containsWorldPosition(position)) {
			sf::Vector2f localPos = map->worldToLocalPosition(position);
			return map->isBlocked(static_cast<int>(localPos.x), static_cast<int>(localPos.y));
		}

		
	}
	return true;
}