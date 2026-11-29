#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <optional>

enum class TransitionDirection
{
	Up,
	Down,
	Left,
	Right
};

struct MapTransition {
	sf::FloatRect trigger;
	std::string targetMapID;
	TransitionDirection direction;
	std::optional<sf::Vector2f> spawnPosition;
};

enum class MapType {
	Interior,
	Exterior
};

struct MapData {
	std::string id;
	std::string texturePath;
	std::string collisionMapPath;
	bool darkenOutside = false;
	MapType type = MapType::Exterior;
	sf::Vector2f worldPosition;
	std::vector<MapTransition> transitions;

};

struct CollisionBoxCorners {
	sf::FloatRect topLeft;
	sf::FloatRect topRight;
	sf::FloatRect bottomLeft;
	sf::FloatRect bottomRight;
};


class Map {
private:
	sf::Texture texture;
	sf::Sprite backgroundSprite;
	sf::Sprite foregroundSprite;
	sf::Image collisionMap;
	bool darkenOutside = false;
	MapType type = MapType::Exterior;
	sf::Vector2f worldPosition;
	std::string id;

	std::vector<MapTransition> transitions;
	

public:
	Map() = default;
	Map(MapData& data);
	void drawBackground(sf::RenderTarget& target);
	void drawForeground(sf::RenderTarget& target);
	const sf::Texture& getTexture() const { return texture; }
	void setTexture(std::string t);
    sf::Sprite& getBackgroundSprite() { return backgroundSprite; }
	sf::Sprite& getForegroundSprite() { return foregroundSprite; }
	sf::Vector2u getSize() const { return texture.getSize(); }
	sf::Vector2f getSpritePosition() const { return backgroundSprite.getPosition(); }
	void setCollisionMap(std::string t);
	void setPosition(const sf::Vector2f& position) { worldPosition = position; backgroundSprite.setPosition(position); }
	sf::Vector2f getPosition() const { return worldPosition; }
	sf::Vector2f worldToLocal(const sf::Vector2f& position) const { return position - worldPosition; }
	bool isBlocked(int x, int y) const;
	sf::Image& getCollisionMap() { return collisionMap; }
	std::vector<MapTransition>& getTransitions() { return transitions; }
	std::string getID() const { return id; }
	MapType getType() const { return type; }
	MapTransition* getTransitionAtPosition(const sf::FloatRect& currentBounds, const sf::FloatRect& previousBounds, const std::optional<TransitionDirection>& horizontal, const std::optional<TransitionDirection>& vertical);
	bool canTriggerTransition(const sf::FloatRect& currentFeet, const sf::FloatRect& previousFeet, const MapTransition& transition, TransitionDirection direction) const;
	static std::vector<MapTransition> loadTransitionsFromJson(const std::string& mapId, const std::string& filePath);
	bool containsWorldPosition(sf::Vector2f position) const;
	sf::Vector2f worldToLocalPosition(sf::Vector2f position) const { return position - worldPosition; }

};

TransitionDirection stringToDirection(const std::string& str);
CollisionBoxCorners getCollisionBoxCorners(const sf::FloatRect& rect);