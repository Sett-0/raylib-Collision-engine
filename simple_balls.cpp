#include <ctime>
#include <vector>

#include <Tracy.hpp>

#include "raylib.h"
#include "raymath.h"

#define NUM_BALLS 2000
#define MIN_R 10
#define MAX_R 20

#define FPS 60
#define WIDTH  1600
#define HEIGHT 800
#define CELLWIDTH  (4 * MAX_R)
#define CELLHEIGHT (4 * MAX_R)
#define GRIDSIZE_X (WIDTH  / CELLWIDTH)
#define GRIDSIZE_Y (HEIGHT / CELLHEIGHT)

#define GRAVITY 0.0f
#define BALL_DENSITY 0.001f
#define ITERATIONS 8
#define SUB_STEP   8
#define DELTA_TIME (1.0f / SUB_STEP)
#define SLOP   0.01f
#define K_SLOP 0.6f
#define RESTITUTION 0.5f
#define VISCOSITY   0.002f
#define RESTING_THRESHOLD ((GRAVITY / SUB_STEP) * 1.5f)

// Used to store data for the resetBall feature
struct BallInitData {
	Vector2 coord;
	Vector2 speed;
	float R;
	size_t homeCellIndex; 
	float mass;
	Color color;
	bool isImmovable;
};

class Ball {
public:
	Vector2 coord;
	Vector2 speed;
	float R;
	size_t homeCellIndex; 
	float mass;
	Color color; 
	bool isEnabled;
	bool isImmovable;
	bool showParentGridCell;
	bool isMouseBall;

	Ball(Vector2 cd, Vector2 sp, float r, Color clr, bool enabled=true, bool immovable=false, bool mouseBall=false, bool showCell=false) {
		coord = cd;
		speed = sp;
		R = r;
		this->updateHomeCellIndex();
		isEnabled = enabled;
		isImmovable = immovable;
		mass = isImmovable ? 0.0f : (BALL_DENSITY * PI * r*r);
		color = clr;
		isMouseBall = mouseBall;
		showParentGridCell = showCell;
		ball = BallInitData { cd, sp, r, homeCellIndex, mass, clr, immovable };
	}
	
	Ball() = default;
	
	void updateHomeCellIndex() {
		size_t cellX = (size_t)(coord.x / CELLWIDTH);
		size_t cellY = (size_t)(coord.y / CELLHEIGHT);
		homeCellIndex = cellY * GRIDSIZE_X + cellX;
	}
	
	void resetBall() {
		if (isMouseBall) return;
		this->coord         = ball.coord;
		this->speed         = ball.speed;
		this->R             = ball.R;
		this->homeCellIndex = ball.homeCellIndex;
		this->color         = ball.color;
	}
	
	void shiftColor() {
		unsigned char shiftVal = 15;
		this->color.r += shiftVal;
		this->color.g += shiftVal;
		this->color.b += shiftVal;
	}

private:
	// Used for the resetBall feature
	BallInitData ball;
};

struct CollisionGrid {
	std::vector<Ball*> grid[GRIDSIZE_X][GRIDSIZE_Y];
	CollisionGrid() {
		size_t averageR = (MIN_R + MAX_R) / 2;
		size_t reserveSize = (size_t)((CELLWIDTH * CELLHEIGHT) / ((2*averageR) * (2*averageR)));
		for (size_t x = 0; x < GRIDSIZE_X; x++)
			for (size_t y = 0; y < GRIDSIZE_Y; y++)
				grid[x][y].reserve(reserveSize);
	}
};

// TODO: I should do the overlapping check using the grid system and not by
// checking each ball against every other. But this only affects the launch time,
// so it's fine for now.
Ball makeRandomBall(const std::vector<Ball>& balls) {
	size_t attempts = 0; 
    const size_t MAX_ATTEMPTS = 1000;
	float R;
	Vector2 coord;
	bool overlapping;
    do {
        overlapping = false;
        attempts++;

        R = GetRandomValue(MIN_R, MAX_R);
        coord = { (float)GetRandomValue(R+1, WIDTH-R-1), (float)GetRandomValue(R+1, HEIGHT-R-1) };
        for (const auto &ball : balls)
			if (CheckCollisionCircles(coord, R, ball.coord, ball.R)) {
				overlapping = true;
				break;
			}
        
		if (attempts > MAX_ATTEMPTS) {
			R = -1.0f; // dummy ball indicator
			break; 
		}
    } while (overlapping);

    float dx = GetRandomValue(-15, 15);
    float dy = GetRandomValue(-150, 150) / 15.0f;
    Vector2 speed = { dx, dy };
	
    unsigned char r = GetRandomValue(0, 225);
    unsigned char g = GetRandomValue(0, 225);
    unsigned char b = GetRandomValue(0, 225);
    Color color = Color { r, g, b, 255 };

    return Ball(coord, speed, R, color);
}

std::vector<Ball> makeRandomBalls(std::vector<Ball>& balls, const int N) {
	ZoneScoped;
	for (size_t i = 0; i < N; i++) {
		Ball newBall = makeRandomBall(balls);
		if (newBall.R != -1.0f) { 
			balls.push_back(newBall); 
		}
		else { 
			continue; 
		}
	}
	return balls;
}

Ball makeBall(const std::vector<Ball>& balls, float R, Color color) {
	size_t attempts = 0; 
    const size_t MAX_ATTEMPTS = 1000;
	Vector2 coord;
	bool overlapping;
    do {
        overlapping = false;
        attempts++;

        coord = { (float)GetRandomValue(R+1, WIDTH-R-1), (float)GetRandomValue(R+1, HEIGHT-R-1) };
        for (const auto &ball : balls)
			if (CheckCollisionCircles(coord, R, ball.coord, ball.R)) {
				overlapping = true;
				break;
			}
        
		if (attempts > MAX_ATTEMPTS) {
			R = -1.0f; // dummy ball indicator
			break; 
		}
    } while (overlapping);

    Vector2 speed = { 0, 0 };

    return Ball(coord, speed, R, color);
}

std::vector<Ball> makeBalls(std::vector<Ball> &balls, const int N, float R, Color color) {
	ZoneScoped;
	for (size_t i = 0; i < N; i++) {
		Ball newBall = makeBall(balls, R, color);
		if (newBall.R != -1.0f) { 
			balls.push_back(newBall); 
		}
		else { 
			continue; 
		}
	}
	return balls;
}
void clearGrid(CollisionGrid &cGrid) {
	ZoneScoped;
	for (size_t x = 0; x < GRIDSIZE_X; x++)
		for (size_t y = 0; y < GRIDSIZE_Y; y++)
			cGrid.grid[x][y].clear();
}

void populateGrid(CollisionGrid &cGrid, std::vector<Ball> &balls) {
	ZoneScoped;
	for (Ball &ball : balls) {
		if (!ball.isEnabled) continue;
		size_t lCell = (size_t)Clamp((ball.coord.x - ball.R) / CELLWIDTH,  0, GRIDSIZE_X-1);
		size_t rCell = (size_t)Clamp((ball.coord.x + ball.R) / CELLWIDTH,  0, GRIDSIZE_X-1);
		size_t tCell = (size_t)Clamp((ball.coord.y - ball.R) / CELLHEIGHT, 0, GRIDSIZE_Y-1);
		size_t bCell = (size_t)Clamp((ball.coord.y + ball.R) / CELLHEIGHT, 0, GRIDSIZE_Y-1);
		
		ball.updateHomeCellIndex();
		for (size_t cellX = lCell; cellX <= rCell; cellX++) {
			for (size_t cellY = tCell; cellY <= bCell; cellY++) {
				cGrid.grid[cellX][cellY].push_back(&ball);
			}
		}
	}
}

void onCollision(Ball *b, Vector2 point) {
	ZoneScopedN("onCollisionWxB");
	Vector2 dist   = Vector2Subtract(point, b->coord);
	float distLen  = Vector2Length(dist);
	if (distLen < 1e-6f) return;
	float pen      = b->R - distLen;
	Vector2 normal = Vector2Scale(dist, 1.0f / distLen);
	
	// Apply penetration slop 
	float correctionCoeff = std::max(0.0f, pen - SLOP) * K_SLOP;
	Vector2 correction = Vector2Scale(normal, correctionCoeff);
	
	if (!(b->mass)) return; // both the ball and the bound are immovable objects
	
	b->coord = Vector2Subtract(b->coord, correction);
	
	// Resolve speed based on masses and elastisity
	float normalVel = Vector2DotProduct(b->speed, normal);
	if (normalVel < 0.0f) return; // Do nothing if ball is are already moving away from the bound
	
	float impulseChange;
	if (normalVel > RESTING_THRESHOLD) {
		impulseChange = (1 + RESTITUTION) * normalVel;
	} 
	else { // RESTITUTION == 0.0f, meaning balls are resting and should not bounce
		impulseChange = normalVel;
	}
	
	b->speed = Vector2Subtract(b->speed, Vector2Scale(normal, impulseChange));
}

void onCollision(Ball *b1, Ball *b2) {
	ZoneScopedN("onCollisionBxB");
	float maxDist  = b1->R + b2->R;
	Vector2 dist   = Vector2Subtract(b2->coord, b1->coord);
	float distLen  = Vector2Length(dist);
	if (distLen < 1e-6f) return;
	float pen      = maxDist - distLen;
	Vector2 normal = Vector2Scale(dist, 1.0f / distLen);
	
	// Apply penetration slop 
	float correctionCoeff = std::max(0.0f, pen - SLOP) * K_SLOP;
	Vector2 correction = Vector2Scale(normal, correctionCoeff);
	
	float invMass1 = b1->mass > 0.0f ? 1.0f / b1->mass : 0.0f;
	float invMass2 = b2->mass > 0.0f ? 1.0f / b2->mass : 0.0f;
	float totalInvMass = invMass1 + invMass2;
	if (!totalInvMass) return; // both balls are immovable objects 
	
	b1->coord = Vector2Subtract(b1->coord, Vector2Scale(correction, invMass1 / totalInvMass));
	b2->coord = Vector2Add     (b2->coord, Vector2Scale(correction, invMass2 / totalInvMass));
	
	// Resolve speed based on masses and elastisity
	Vector2 relVel = Vector2Subtract(b1->speed, b2->speed);
	float normalVel = Vector2DotProduct(relVel, normal);
	if (normalVel < 0.0f) return; // Do nothing if balls are already moving apart
	
	float impulseChange;
	if (normalVel > RESTING_THRESHOLD) {
		impulseChange = (1.0f / totalInvMass) * (1 + RESTITUTION) * normalVel;
	} 
	else { // RESTITUTION == 0.0f, meaning balls are resting and should not bounce
		impulseChange = (1.0f / totalInvMass) * normalVel;
	}
	
	b1->speed = Vector2Subtract(b1->speed, Vector2Scale(normal, invMass1 * impulseChange));
	b2->speed = Vector2Add     (b2->speed, Vector2Scale(normal, invMass2 * impulseChange));
}

void resolveCollisions(CollisionGrid &cGrid) {
	ZoneScoped;
	for (size_t iter = 0; iter < ITERATIONS; iter++) {
		for (size_t x = 0; x < GRIDSIZE_X; x++) {
			for (size_t y = 0; y < GRIDSIZE_Y; y++) {
				auto &bucket = cGrid.grid[x][y];
				size_t currentCellIndex = y * GRIDSIZE_X + x;
				for (size_t i = 0; i < bucket.size(); i++) {
					// Collision type: Ball : lBound
					if (x == 0) {
						if (bucket[i]->coord.x - bucket[i]->R < 0.0f) {
							onCollision(bucket[i], { 0.0f, bucket[i]->coord.y });
						}
					}
					
					// Collision type: Ball : rBound
					else if (x == GRIDSIZE_X-1) {
						if (bucket[i]->coord.x + bucket[i]->R > WIDTH) {
							onCollision(bucket[i], { (float)WIDTH, bucket[i]->coord.y });
						}
					}
					
					// Collision type: Ball : tBound
					if (y == 0) {
						if (bucket[i]->coord.y - bucket[i]->R < 0.0f) {
							onCollision(bucket[i], { bucket[i]->coord.x, 0.0f });
						}
					}
					
					// Collision type: Ball : bBound
					else if (y == GRIDSIZE_Y-1) {
						if (bucket[i]->coord.y + bucket[i]->R > HEIGHT) {
							onCollision(bucket[i], { bucket[i]->coord.x, (float)HEIGHT });
						}
					}
					
					// Collision type: Ball : Ball
					if (bucket.size() > 1) {
						for (size_t j = i + 1; j < bucket.size(); j++) {
							size_t targetCellIndex = std::min(bucket[i]->homeCellIndex, bucket[j]->homeCellIndex);
							//if (currentCellIndex != targetCellIndex) continue;
							if (CheckCollisionCircles(bucket[i]->coord, bucket[i]->R, bucket[j]->coord, bucket[j]->R)) {
								onCollision(bucket[i], bucket[j]);
							}
						}
					}
				}
			}
		}
	}
}

int main() {
	InitWindow(WIDTH, HEIGHT, "Mouse ball");
	SetTargetFPS(FPS);
	SetRandomSeed(std::time(0));
	CollisionGrid cGrid{};
	
	std::vector<Ball> balls;
	
	Ball ball1 = Ball({ WIDTH/2,   HEIGHT/3   }, {   0, 0 }, 100, RED);
	Ball ball2 = Ball({ WIDTH/2,   HEIGHT-101 }, {   0, 0 }, 100, BLUE);
	Ball ball3 = Ball({ 101,       HEIGHT-351 }, {   8, 0 }, 100, YELLOW);
	Ball ball4 = Ball({ WIDTH-101, 101        }, { -10, 0 }, 50,  PURPLE);
	Ball ball5 = Ball({ 300,       500        }, {   0, 0 }, 75,  GRAY, true, true);
	//balls = { ball1, ball2, ball3, ball4, ball5 };
	balls.push_back(ball5);
	
	Ball mouseBall = Ball(GetMousePosition(), { 0, 0 }, MAX_R * 2, GRAY, false, true, true);
	balls.push_back(mouseBall);
	
	//makeBalls(balls, NUM_BALLS, MIN_R, BLUE);
	makeRandomBalls(balls, NUM_BALLS);
	//for (auto &ball : balls) ball.showParentGridCell = true;
	
	while (!WindowShouldClose()) {
		ZoneScoped;
		BeginDrawing();
		ClearBackground(RAYWHITE);
		
		// Drawing the collison grid
		for (size_t x = 1; x <= GRIDSIZE_X; x++) {
			ZoneScopedN("Grid draw")
			for (size_t y = 1; y <= GRIDSIZE_Y; y++) {
				Vector2 rowStart = { 0,     CELLHEIGHT * (float)y };
				Vector2 rowEnd   = { WIDTH, CELLHEIGHT * (float)y };
				DrawLineDashed(rowStart, rowEnd, 5, 5, LIGHTGRAY);
				
				Vector2 colStart = { CELLWIDTH * (float)x, 0      };
				Vector2 colEnd   = { CELLWIDTH * (float)x, HEIGHT };
				DrawLineDashed(colStart, colEnd, 5, 5, LIGHTGRAY);
			}
		}
		
		// Reset balls option
		if (IsKeyPressed(KEY_R)) {
			for (Ball &ball : balls) {
				ball.resetBall();
			}
		}
		
		// Updating ball
		for (size_t step = 0; step < SUB_STEP; step++) {
			ZoneScopedN("Ball update")
			for (Ball &ball : balls) {
				if (ball.isMouseBall) {
					if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
						ball.isEnabled = true;
						ball.coord = GetMousePosition();
						ball.speed = Vector2Scale(GetMouseDelta(), 0.3f);
						continue;
					} else {
						ball.isEnabled = false;
					}
				}
				if (ball.isImmovable) continue;
				ball.speed.y += GRAVITY * DELTA_TIME;
				ball.speed = Vector2Scale(ball.speed, 1.0f - VISCOSITY);
				ball.coord = Vector2Add(ball.coord, Vector2Scale(ball.speed, DELTA_TIME));
			}
		
			// Collision handling
			clearGrid(cGrid);
			populateGrid(cGrid, balls);
			resolveCollisions(cGrid);
		}
		
		
		// Drawing balls
		for (Ball &ball : balls) {
			ZoneScopedN("Ball draw")
			if (ball.showParentGridCell) {
				for (size_t x = 0; x < GRIDSIZE_X; x++) {
					for (size_t y = 0; y < GRIDSIZE_Y; y++) {
						const auto &bucket = cGrid.grid[x][y];
						for (const auto &el : bucket) {
							if (&ball == el) {
								int   w = CELLWIDTH;
								int   h = CELLHEIGHT;
								Color c = (c = ball.color, c.a = 64, c);
								DrawRectangle(x*w, y*h, w, h, c);
							}
						}
					}
				}
			}
			if (ball.isEnabled) DrawCircleV(ball.coord, ball.R, ball.color);
		}

		DrawText(TextFormat("%d", GetFPS()), 20, 20, 50, ORANGE);
		// DrawText(TextFormat(" x: %s%f", balls[0].coord.x >= 0 ? " " : "", balls[0].coord.x), 20,           20,  30, BLACK);
		// DrawText(TextFormat(" y: %s%f", balls[0].coord.y >= 0 ? " " : "", balls[0].coord.y), 20,           50,  30, BLACK);
		// DrawText(TextFormat("dx: %s%f", balls[0].speed.x >= 0 ? " " : "", balls[0].speed.x), 20,           80,  30, BLACK);
		// DrawText(TextFormat("dy: %s%f", balls[0].speed.y >= 0 ? " " : "", balls[0].speed.y), 20,           110, 30, BLACK);
		// DrawText(TextFormat("MousePos: { %d, %d }", GetMouseX(), GetMouseY()), 20, 110, 30, BLACK);
		DrawText(TextFormat("Balls count: %d", balls.size()), 20, 110, 30, BLACK);
		EndDrawing();
		FrameMark;
	}
	CloseWindow();
	return 0;
}
