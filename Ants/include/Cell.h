#pragma once

class Cell
{
public:
	Cell(int x, int y);
	float pheromone_food;
	float pheromone_home;
	bool wall = false;
	int homeDistance = -1;
	int x;
	int y;
};
