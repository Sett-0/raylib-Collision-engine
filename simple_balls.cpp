#include <ctime>
#include <vector>

#include <Tracy.hpp>

#include "raylib.h"
#include "raymath.h"

#define NUM_BALLS 4000
#define MIN_R 5
#define MAX_R 5

#define FPS 60
#define WIDTH  1600
#define HEIGHT 800
#define CELLWIDTH (2 * MAX_R)
#define GRIDLEN_X (WIDTH  / CELLWIDTH)
#define GRIDLEN_Y (HEIGHT / CELLWIDTH)
#define GRIDLEN (GRIDLEN_X * GRIDLEN_Y)

#define GRAVITY 0.5f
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
	float mass;
	Color color;
	bool isImmovable;
};

class Ball {
public:
	Vector2 coord;
	Vector2 speed;
	float R;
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
		isEnabled = enabled;
		isImmovable = immovable;
		mass = isImmovable ? 0.0f : (BALL_DENSITY * PI * r*r);
		color = clr;
		isMouseBall = mouseBall;
		showParentGridCell = showCell;
		ball = BallInitData { cd, sp, r, mass, clr, immovable };
	}
	
	Ball() = default;
	
	void resetBall() {
		if (isMouseBall) return;
		this->coord         = ball.coord;
		this->speed         = ball.speed;
		this->R             = ball.R;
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

void calculateCells(const std::vector<Ball> &balls, std::vector<size_t> &ballCell, std::vector<size_t> &cellStart, std::vector<size_t> &sortedBalls) {
	ZoneScoped;
	std::fill(cellStart.begin(), cellStart.end(), 0);
	for (size_t i = 0; i < balls.size(); ++i) {
		size_t cellX = (size_t)Clamp(balls[i].coord.x / CELLWIDTH, 0, GRIDLEN_X - 1);
		size_t cellY = (size_t)Clamp(balls[i].coord.y / CELLWIDTH, 0, GRIDLEN_Y - 1);
		size_t cell = cellY * GRIDLEN_X + cellX;
		ballCell[i] = cell;
		cellStart[cell]++;
	}
	
	// Sorting balls by cell index using counting sort 
	for (size_t i = 1; i < cellStart.size(); i++) {
		cellStart[i] += cellStart[i - 1];
	}
	for (size_t ballIndex = 0; ballIndex < balls.size(); ballIndex++) {
		size_t cell = ballCell[ballIndex];
		sortedBalls[--cellStart[cell]] = ballIndex;
	}
}

void onCollision(Ball &b, Vector2 point) {
	ZoneScopedN("onCollisionWxB");
	Vector2 dist   = Vector2Subtract(point, b.coord);
	float distLen  = Vector2Length(dist);
	if (distLen < 1e-6f) return;
	float pen      = b.R - distLen;
	Vector2 normal = Vector2Scale(dist, 1.0f / distLen);
	
	// Apply penetration slop 
	float correctionCoeff = std::max(0.0f, pen - SLOP) * K_SLOP;
	Vector2 correction = Vector2Scale(normal, correctionCoeff);
	
	if (!(b.mass)) return; // both the ball and the bound are immovable objects
	
	b.coord = Vector2Subtract(b.coord, correction);
	
	// Resolve speed based on masses and elastisity
	float normalVel = Vector2DotProduct(b.speed, normal);
	if (normalVel < 0.0f) return; // Do nothing if ball is are already moving away from the bound
	
	float impulseChange;
	if (normalVel > RESTING_THRESHOLD) {
		impulseChange = (1 + RESTITUTION) * normalVel;
	} 
	else { // RESTITUTION == 0.0f, meaning balls are resting and should not bounce
		impulseChange = normalVel;
	}
	
	b.speed = Vector2Subtract(b.speed, Vector2Scale(normal, impulseChange));
}

void onCollision(Ball &b1, Ball &b2) {
	ZoneScopedN("onCollisionBxB");
	float maxDist  = b1.R + b2.R;
	Vector2 dist   = Vector2Subtract(b2.coord, b1.coord);
	float distLen  = Vector2Length(dist);
	if (distLen < 1e-6f) return;
	float pen      = maxDist - distLen;
	Vector2 normal = Vector2Scale(dist, 1.0f / distLen);
	
	// Apply penetration slop 
	float correctionCoeff = std::max(0.0f, pen - SLOP) * K_SLOP;
	Vector2 correction = Vector2Scale(normal, correctionCoeff);
	
	float invMass1 = b1.mass > 0.0f ? 1.0f / b1.mass : 0.0f;
	float invMass2 = b2.mass > 0.0f ? 1.0f / b2.mass : 0.0f;
	float totalInvMass = invMass1 + invMass2;
	if (!totalInvMass) return; // both balls are immovable objects 
	
	b1.coord = Vector2Subtract(b1.coord, Vector2Scale(correction, invMass1 / totalInvMass));
	b2.coord = Vector2Add     (b2.coord, Vector2Scale(correction, invMass2 / totalInvMass));
	
	// Resolve speed based on masses and elastisity
	Vector2 relVel = Vector2Subtract(b1.speed, b2.speed);
	float normalVel = Vector2DotProduct(relVel, normal);
	if (normalVel < 0.0f) return; // Do nothing if balls are already moving apart
	
	float impulseChange;
	if (normalVel > RESTING_THRESHOLD) {
		impulseChange = (1.0f / totalInvMass) * (1 + RESTITUTION) * normalVel;
	} 
	else { // RESTITUTION == 0.0f, meaning balls are resting and should not bounce
		impulseChange = (1.0f / totalInvMass) * normalVel;
	}
	
	b1.speed = Vector2Subtract(b1.speed, Vector2Scale(normal, invMass1 * impulseChange));
	b2.speed = Vector2Add     (b2.speed, Vector2Scale(normal, invMass2 * impulseChange));
}

void resolveWallCollisions(Ball &ball, int cellX, int cellY) {
	// Collision type: Ball : lBound
	if (cellX == 0) {
		if (ball.coord.x - ball.R < 0.0f) {
			onCollision(ball, { 0.0f, ball.coord.y });
		}
	}
	
	// Collision type: Ball : rBound
	else if (cellX == GRIDLEN_X - 1) {
		if (ball.coord.x + ball.R > WIDTH) {
			onCollision(ball, { (float)WIDTH, ball.coord.y });
		}
	}
	
	// Collision type: Ball : tBound
	if (cellY == 0) {
		if (ball.coord.y - ball.R < 0.0f) {
			onCollision(ball, { ball.coord.x, 0.0f });
		}
	}
	
	// Collision type: Ball : bBound
	else if (cellY == GRIDLEN_Y - 1) {
		if (ball.coord.y + ball.R > HEIGHT) {
			onCollision(ball, { ball.coord.x, (float)HEIGHT });
		}
	}
}

void resolveCollisions(std::vector<Ball> &balls, const std::vector<size_t> &cellStart, const std::vector<size_t> &sortedBalls, Ball &mouseBall) {
	ZoneScoped;
	for (size_t iter = 0; iter < ITERATIONS; iter++) {
		if (mouseBall.isEnabled) {
			int cellX = (int)Clamp(mouseBall.coord.x / CELLWIDTH, 0, GRIDLEN_X - 1);
			int cellY = (int)Clamp(mouseBall.coord.y / CELLWIDTH, 0, GRIDLEN_Y - 1);
			
			resolveWallCollisions(mouseBall, cellX, cellY);
		}
		
		for (size_t i = 0; i < balls.size(); i++) {
			if (!balls[i].isEnabled) continue;
			int cellX = (int)Clamp(balls[i].coord.x / CELLWIDTH, 0, GRIDLEN_X - 1);
			int cellY = (int)Clamp(balls[i].coord.y / CELLWIDTH, 0, GRIDLEN_Y - 1);

			resolveWallCollisions(balls[i], cellX, cellY);
			
			// Collision type: Ball : Ball
			if (mouseBall.isEnabled) {
				if (CheckCollisionCircles(balls[i].coord, balls[i].R, mouseBall.coord, mouseBall.R)) {
					onCollision(balls[i], mouseBall);
				}
			}
			
			for (int dx = -1; dx <= 1; dx++) {
				for (int dy = -1; dy <= 1; dy++) {
					int neighborX = cellX + dx;
					int neighborY = cellY + dy;
					if (neighborX < 0 || neighborY < 0 || neighborX >= GRIDLEN_X || neighborY >= GRIDLEN_Y) continue;
					
					size_t neighbor = neighborY * GRIDLEN_X + neighborX;
					for (size_t k = cellStart[neighbor]; k < cellStart[neighbor + 1]; k++) {
						size_t j = sortedBalls[k];
						if (!balls[j].isEnabled) continue;
						if (i >= j) continue;
						if (CheckCollisionCircles(balls[i].coord, balls[i].R, balls[j].coord, balls[j].R)) {
							onCollision(balls[i], balls[j]);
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
	
	std::vector<Ball> balls;
	
	Ball ball1 = Ball({ WIDTH/2,   HEIGHT/3   }, {   0, 0 }, 100, RED);
	Ball ball2 = Ball({ WIDTH/2,   HEIGHT-101 }, {   0, 0 }, 100, BLUE);
	Ball ball3 = Ball({ 101,       HEIGHT-351 }, {   8, 0 }, 100, YELLOW);
	Ball ball4 = Ball({ WIDTH-101, 101        }, { -10, 0 }, 50,  PURPLE);
	Ball ball5 = Ball({ 300,       500        }, {   0, 0 }, 75,  GRAY, true, true);
	//balls = { ball1, ball2, ball3, ball4, ball5 };
	//balls.push_back(ball5);
	
	Ball mouseBall = Ball(GetMousePosition(), { 0, 0 }, 50, GRAY, false, true, true);
	
	makeBalls(balls, NUM_BALLS, MIN_R, BLUE);
	//makeRandomBalls(balls, NUM_BALLS);
	//for (auto &ball : balls) ball.showParentGridCell = true;
	
	std::vector<size_t> ballCell(balls.size());
	std::vector<size_t> cellStart(GRIDLEN + 1);
	std::vector<size_t> sortedBalls(balls.size());
	
	int ballTextureSize = (int)(MIN_R * 2) + 2;
	RenderTexture2D ballTexture = LoadRenderTexture(ballTextureSize, ballTextureSize);
	
	BeginTextureMode(ballTexture);
		ClearBackground(BLANK);
		DrawCircleV({ ballTextureSize / 2.0f, ballTextureSize / 2.0f }, MIN_R, WHITE);
	EndTextureMode();
	
	SetTextureFilter(ballTexture.texture, TEXTURE_FILTER_BILINEAR);
	
	while (!WindowShouldClose()) {
		ZoneScoped;
		BeginDrawing();
		ClearBackground(RAYWHITE);
		
		// Drawing the collison grid
		// TODO: Use texture for this
		// for (size_t y = 1; y <= GRIDLEN_Y; y++) {
			// ZoneScopedN("Grid draw X")
			// Vector2 rowStart = { 0,     CELLWIDTH * (float)y };
			// Vector2 rowEnd   = { WIDTH, CELLWIDTH * (float)y };
			// DrawLineDashed(rowStart, rowEnd, 5, 5, LIGHTGRAY);
		// }	
		// for (size_t x = 1; x <= GRIDLEN_X; x++) {
			// ZoneScopedN("Grid draw Y")
			// Vector2 colStart = { CELLWIDTH * (float)x, 0      };
			// Vector2 colEnd   = { CELLWIDTH * (float)x, HEIGHT };
			// DrawLineDashed(colStart, colEnd, 5, 5, LIGHTGRAY);
		// }
		
		// Reset balls option
		if (IsKeyPressed(KEY_R)) {
			for (Ball &ball : balls) {
				ball.resetBall();
			}
		}
		
		// Updating ball
		for (size_t step = 0; step < SUB_STEP; step++) {
			ZoneScopedN("Ball update")
			if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
				mouseBall.isEnabled = true;
				mouseBall.coord = GetMousePosition();
				mouseBall.speed = Vector2Scale(GetMouseDelta(), 0.3f);
			} else {
				mouseBall.isEnabled = false;
			}
				
			for (Ball &ball : balls) {
				if (ball.isImmovable) continue;
				ball.speed.y += GRAVITY * DELTA_TIME;
				ball.speed = Vector2Scale(ball.speed, 1.0f - VISCOSITY);
				ball.coord = Vector2Add(ball.coord, Vector2Scale(ball.speed, DELTA_TIME));
			}
		
			// Collision handling
			calculateCells(balls, ballCell, cellStart, sortedBalls);
			resolveCollisions(balls, cellStart, sortedBalls, mouseBall);
		}
		
		
		// Drawing balls
		for (Ball &ball : balls) {
			ZoneScopedN("Ball draw")
			if (!ball.isEnabled) continue;
			if (ball.showParentGridCell) {
				size_t x = (size_t)Clamp(ball.coord.x / CELLWIDTH, 0, GRIDLEN_X - 1) * CELLWIDTH;
				size_t y = (size_t)Clamp(ball.coord.y / CELLWIDTH, 0, GRIDLEN_Y - 1) * CELLWIDTH;
				Color c = (c = ball.color, c.a = 64, c);
				DrawRectangle(x, y, CELLWIDTH, CELLWIDTH, c);
			}
			DrawTextureV(
				ballTexture.texture, 
				{ ball.coord.x - ballTextureSize / 2.0f, ball.coord.y - ballTextureSize / 2.0f },
				ball.color
			);
		}
		if (mouseBall.isEnabled) DrawCircleV(mouseBall.coord, mouseBall.R, mouseBall.color);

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
	UnloadRenderTexture(ballTexture);
	CloseWindow();
	return 0;
}
