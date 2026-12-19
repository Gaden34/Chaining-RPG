#pragma once
#include <SFML/Graphics.hpp>
#include <unordered_map>
#include <vector>
#include <memory>
#include "map.h"

enum class WorldMode {
	Exterior,
	Interior
};


class World {
private:
	std::unordered_map <std::string, MapData> mapDefinitions;
	std::vector<std::unique_ptr<Map>> loadedMaps;
	bool drawExteriorDarkened = false;
	std::string currentMapID;
	Map* currentMap = nullptr;
	WorldMode worldMode = WorldMode::Exterior;

public:
	void drawBackground(sf::RenderTarget& target);
	void drawForeground(sf::RenderTarget& target);
	void loadMapData();
	void loadMap(const std::string& mapID);
	void updateMapLoading(const sf::FloatRect& cameraBounds);
	void unloadMap(const std::string& mapID);
	void setCurrentMap(const std::string& mapID);
	std::string getCurrentMapID() const { return currentMapID; }
	const Map& getCurrentMap() const { return *currentMap; }
	WorldMode getWorldMode() const { return worldMode; }
	std::vector<std::unique_ptr<Map>>& getLoadedMaps();
	bool isMapLoaded(const std::string& mapID) const;
	Map* getMapAtPosition(sf::Vector2f position) const;
	bool isBlocked(sf::Vector2f position) const;
};