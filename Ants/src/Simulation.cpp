#include <queue>
#include "../include/Simulation.h"

using namespace utils;

Simulation::Simulation(int width,
	int height,
	Vector2 size_cell,
	int count_ants,
	float evaporation_rate,
	float pheromone_deposit,
	float speed_ant,
	int radius_home,
	int count_food_sources,
	int radius_food_source,
	int count_food_to_source,
	int supply_pheromone)
{
	this->width = width;
	this->height = height;
	this->size_cell = size_cell;
	this->count_ants = count_ants;
	this->evaporation_rate = evaporation_rate;
	this->pheromone_deposit = pheromone_deposit;
	this->speed_ant = speed_ant;
	this->radius_home = radius_home;
	this->count_food_sources = count_food_sources;
	this->radius_food_source = radius_food_source;
	this->count_food_to_source = count_food_to_source;
	this->supply_pheromone = supply_pheromone;
}
void Simulation::init()
{
	home_position = { randomFloat(width / 4, (width / 4) * 3), randomFloat(height / 4, (height / 4) * 3) };
	size_map = { width / size_cell.x, height / size_cell.y };
	for (int i = 0; i < count_ants; ++i)
	{
		ants.push_back(Ant(randomFloat(0.f, PI * 2), home_position, Target::FOOD, supply_pheromone));
	}
	for (int i = 0; i < size_map.y; ++i)
	{
		map.push_back(std::vector<Cell>());
		for (int j = 0; j < size_map.x; ++j)
		{
			map[i].push_back(Cell(j, i));
		}
	}
	for (int i = 0; i < count_food_sources; ++i)
	{
		food_sources.push_back(FoodSource({ randomFloat(width / 4, (width / 4) * 3), randomFloat(height / 4, (height / 4) * 3) }, count_food_to_source, radius_food_source));
	}
}

bool Simulation::open(Vector2 p) const
{
	return p.x >= 0 && p.y >= 0 && p.x < width && p.y < height
		&& !map[int(p.y / size_cell.y)][int(p.x / size_cell.x)].wall;
}

void Simulation::paint(Vector2 from, Vector2 to, bool wall)
{
	const int steps = std::max(1, int(ceilf(distance(from, to) / 2)));
	for (int i = 0; i <= steps; ++i)
	{
		Vector2 p{from.x + (to.x-from.x)*i/steps, from.y + (to.y-from.y)*i/steps};
		if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) continue;
		int cx = int(p.x / size_cell.x), cy = int(p.y / size_cell.y);
		for (int y = std::max(0, cy-1); y <= std::min(int(map.size())-1, cy+1); ++y)
		for (int x = std::max(0, cx-1); x <= std::min(int(map[y].size())-1, cx+1); ++x)
		{
			auto& cell = map[y][x];
			if (cell.wall == wall) continue;
			Vector2 center{(x+0.5f)*size_cell.x, (y+0.5f)*size_cell.y};
			float margin = 0.5f * hypotf(size_cell.x, size_cell.y);
			if (wall && (distance(center, home_position) <= radius_home + margin ||
				std::any_of(food_sources.begin(), food_sources.end(), [&](const FoodSource& food){
					return distance(center, food.position) <= food.radius + margin;
				}) || std::any_of(ants.begin(), ants.end(), [&](const Ant& ant){
					return int(ant.position.x/size_cell.x)==x && int(ant.position.y/size_cell.y)==y;
				}))) continue;
			cell.wall = wall;
			cell.pheromone_food = 0;
			layoutChanged = true;
		}
	}
}

// Recompute shortest walking distances only after the user edits the map.
void Simulation::rebuildHomeDistances()
{
	for (auto& row : map) for (auto& cell : row) cell.homeDistance = -1;
	auto& start = map[int(home_position.y/size_cell.y)][int(home_position.x/size_cell.x)];
	std::queue<Cell*> queue;
	start.homeDistance = 0;
	queue.push(&start);
	while (!queue.empty())
	{
		auto& cell = *queue.front();
		queue.pop();
		const int dx[]{1,-1,0,0}, dy[]{0,0,1,-1};
		for (int k=0; k<4; ++k)
		{
			int x=cell.x+dx[k], y=cell.y+dy[k];
			if (y<0 || y>=int(map.size()) || x<0 || x>=int(map[y].size())) continue;
			auto& next=map[y][x];
			if (next.wall || next.homeDistance>=0) continue;
			next.homeDistance=cell.homeDistance+1;
			queue.push(&next);
		}
	}
	layoutChanged=false;
}

void Simulation::update(float dt)
{
	if (layoutChanged) rebuildHomeDistances();
	const float decay = powf(evaporation_rate, dt*60);
	for (auto& row : map) for (auto& cell : row) cell.pheromone_food *= decay;
	for (auto& ant : ants)
	{
		auto& here = map[int(ant.position.y/size_cell.y)][int(ant.position.x/size_cell.x)];
		float heading = ant.angle + randomFloat(-0.15f, 0.15f);
		if (ant.target == Target::HOME && here.homeDistance > 0)
		{
			Vector2 waypoint = home_position;
			float closest = 1e30f;
			for (int dy=-1; dy<=1; ++dy)
			for (int dx=-1; dx<=1; ++dx)
			{
				Vector2 center{(here.x+dx+0.5f)*size_cell.x,(here.y+dy+0.5f)*size_cell.y};
				if (!open(center) || !open({center.x, ant.position.y}) || !open({ant.position.x, center.y})) continue;
				int d = map[here.y+dy][here.x+dx].homeDistance;
				if (d<0 || d>=here.homeDistance) continue;
				float score = d + distance(center,home_position)/(width+height);
				if (score<closest) { closest=score; waypoint=center; }
			}
			heading = atan2f(waypoint.y-ant.position.y,waypoint.x-ant.position.x);
			// In open space steer towards the nest independently of grid axes.
			float homeAngle = atan2f(home_position.y-ant.position.y, home_position.x-ant.position.x);
			float bend = 0.18f * sinf(0.026f * distance(ant.position, home_position));
			float desired = homeAngle + bend;
			Vector2 forward = getDirection(desired);
			Vector2 probe{ant.position.x + 14*forward.x, ant.position.y + 14*forward.y};
			if (open(probe) && open({probe.x, ant.position.y}) && open({ant.position.x, probe.y}))
			{
				int downhill = map[int(probe.y/size_cell.y)][int(probe.x/size_cell.x)].homeDistance;
				if (downhill >= 0 && downhill < here.homeDistance)
					heading = ant.angle + std::clamp(remainderf(desired-ant.angle, 2*PI), -6.f*dt, 6.f*dt);
			}
		}
		else if (ant.target == Target::FOOD)
		{
			float best = 0.012f;
			for (int k : {0,-1,1,-2,2})
			{
				float angle = ant.angle + k*0.32f;
				Vector2 dir = getDirection(angle);
				for (int r=1; r<=4; ++r)
				{
					Vector2 p{ant.position.x + dir.x*r*size_cell.x, ant.position.y + dir.y*r*size_cell.y};
					if (!open(p)) break;
					float signal = map[int(p.y/size_cell.y)][int(p.x/size_cell.x)].pheromone_food;
					float score = signal*(1-0.08f*abs(k));
					if (score>best) { best=score; heading=ant.angle + std::clamp(k*0.32f, -6.f*dt, 6.f*dt); }
				}
			}
		}
		Vector2 dir=getDirection(heading);
		Vector2 next{ant.position.x+dir.x*speed_ant*dt, ant.position.y+dir.y*speed_ant*dt};
		if (!open(next) || !open({next.x,ant.position.y}) || !open({ant.position.x,next.y}))
		{
			ant.angle += randomFloat(1.7f,4.6f);
			continue;
		}
		ant.position=next;
		ant.angle=heading;
		if (ant.target==Target::HOME)
		{
			auto& cell=map[int(next.y/size_cell.y)][int(next.x/size_cell.x)];
			cell.pheromone_food=std::max(cell.pheromone_food,ant.pheromone_supply/supply_pheromone);
			ant.pheromone_supply *= expf(-pheromone_deposit*dt);
			if (circle_collision(next,home_position,radius_home))
			{
				ant.target=Target::FOOD;
				ant.angle+=PI;
			}
		}
		else
		{
			auto it=std::find_if(food_sources.begin(),food_sources.end(),[&](const FoodSource& f){
				return circle_collision(next,f.position,f.radius);
			});
			if (it!=food_sources.end())
			{
				ant.target=Target::HOME;
				ant.pheromone_supply=supply_pheromone;
				if (--it->count_food==0) food_sources.erase(it);
			}
		}
	}
}
