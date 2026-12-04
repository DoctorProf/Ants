#include "include/Simulation.h"
#include <string>

Texture2D loadSprite(const char* name)
{
	std::string path = std::string(GetApplicationDirectory()) + "assets/" + name;
	return LoadTexture(path.c_str());
}

void drawSprite(Texture2D texture, Vector2 center, float radius)
{
	DrawTexturePro(texture, {0, 0, float(texture.width), float(texture.height)},
		{center.x, center.y, 2*radius, 2*radius}, {radius, radius}, 0, WHITE);
}

// Keep visual trails at sub-cell precision. Bilinear splats retain bends and
// let repeated journeys brighten the same narrow strip of ground.
class TrailLayer
{
public:
	TrailLayer(int width, int height) : width(width/2), height(height/2),
		strength(this->width*this->height), pixels(strength.size())
	{
		Image image{pixels.data(), this->width, this->height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
		texture = LoadTextureFromImage(image);
		SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
	}

	void mark(Vector2 p)
	{
		float x = p.x*0.5f-0.5f, y = p.y*0.5f-0.5f;
		int left = int(floorf(x)), top = int(floorf(y));
		for (int j=0; j<2; ++j)
		for (int i=0; i<2; ++i)
		{
			int col = left+i, row = top+j;
			if (col<0 || col>=width || row<0 || row>=height) continue;
			float weight = (1-fabsf(x-col))*(1-fabsf(y-row));
			float& value = strength[row*width+col];
			value += (1-value)*0.20f*weight;
		}
	}

	void draw(float dt)
	{
		float fade = expf(-0.55f*dt);
		for (size_t i=0; i<strength.size(); ++i)
		{
			strength[i] *= fade;
			pixels[i] = {106, 175, 115, static_cast<unsigned char>(185*strength[i])};
		}
		UpdateTexture(texture, pixels.data());
		DrawTextureEx(texture, {0,0}, 0, 2, WHITE);
	}

	void unload() { UnloadTexture(texture); }

private:
	int width, height;
	std::vector<float> strength;
	std::vector<Color> pixels;
	Texture2D texture{};
};

int main()
{
	SetConfigFlags(FLAG_MSAA_4X_HINT);
	InitWindow(1280, 720, "Ants");
	SetTargetFPS(60);

	const int WIDTH = 1280;
	const int HEIGHT = 720;

	Simulation simulation = Simulation(WIDTH, HEIGHT, { 5, 5 }, 500, 0.995f, 0.1f, 120.f, 30, 1, 20, 1000, 500.f);

	simulation.init();
	Texture2D nest = loadSprite("anthill.png"), food = loadSprite("food.png");
	TrailLayer trails(WIDTH, HEIGHT);
	Vector2 previous{};
	int previousTool = 0;
	float elapsed = 0;

	while (!WindowShouldClose())
	{
		float dt = GetFrameTime();
		Vector2 mouse = GetMousePosition();
		int tool = IsMouseButtonDown(MOUSE_RIGHT_BUTTON) ? 2 :
			(IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) && IsMouseButtonDown(MOUSE_LEFT_BUTTON) ? 1 : 0;
		if (tool)
			simulation.paint(tool == previousTool ? previous : mouse, mouse, tool == 1);
		else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && simulation.open(mouse))
			simulation.food_sources.emplace_back(mouse, simulation.count_food_to_source, simulation.radius_food_source);
		previous = mouse;
		previousTool = tool;
		constexpr float step = 1.f/60;
		elapsed += std::min(dt, 0.1f);
		while (elapsed >= step)
		{
			simulation.update(step);
			for (const auto& ant : simulation.ants)
				if (ant.target == Target::HOME) trails.mark(ant.position);
			elapsed -= step;
		}

		BeginDrawing();
		ClearBackground(BLACK);
		trails.draw(dt);
		for (auto& row : simulation.map)
		{
			for (auto& cell : row)
			{
				if (cell.wall)
				{
					DrawRectangle(cell.x*simulation.size_cell.x, cell.y*simulation.size_cell.y,
						simulation.size_cell.x, simulation.size_cell.y, Color{83, 101, 114, 255});
					}
			}
		}
		for (auto& ant : simulation.ants) {
			Color color = ant.target == Target::FOOD ? Color{139, 158, 133, 155} : Color{245, 153, 111, 230};
			Vector2 tail{ant.position.x - 2*cosf(ant.angle), ant.position.y - 2*sinf(ant.angle)};
			DrawLineEx(tail, ant.position, 1.4f, color);
		}
		drawSprite(nest, simulation.home_position, simulation.radius_home);
		for (auto& source : simulation.food_sources)
		{
			drawSprite(food, source.position, source.radius);
			DrawText(std::to_string(source.count_food).c_str(), source.position.x - source.radius / 2, source.position.y + source.radius, 12, Color(255, 255, 255, 255));
		}
		DrawText("LMB: food    Shift + LMB: wall    RMB: erase wall", 10, 10, 16, RAYWHITE);
		EndDrawing();
	}
	trails.unload();
	UnloadTexture(nest);
	UnloadTexture(food);
	CloseWindow();
	return 0;
}
