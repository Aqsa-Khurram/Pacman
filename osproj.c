#include <SFML/Graphics.h>
#include <SFML/Window.h>
#include <SFML/System.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <pthread.h>
#include <SFML/Audio.h>
#include <semaphore.h>

#define NUM_KEYS 2
#define NUM_PERMITS 2
#define ROWS 20  
#define COLS 25  
#define TILE_SIZE 32  
#define MAX_FOOD (ROWS * COLS)  
#define MAX_POWER_PELLETS 5 
#define POWER_PELLET_POSITIONS_COUNT 4  
#define MAX_GHOSTS 4
#define POWER_MODE_DURATION 5.0f
#define CHERRY_SPAWN_TIME 7.0f 
#define CHERRY_POINTS 100      

sem_t keySemaphore;
sem_t permitSemaphore;
sem_t uiFinishedSemaphore;
sem_t gameEngineFinished;
pthread_mutex_t threadsCompletedMutex = PTHREAD_MUTEX_INITIALIZER;
int uiThreadCompleted = 0;
int gameEngineThreadCompleted = 0;
int ghostThreadsCompleted[MAX_GHOSTS] = {0};
pthread_mutex_t welcomeMutex;
pthread_mutex_t cherryMutex = PTHREAD_MUTEX_INITIALIZER;
sem_t ghostsFinished[MAX_GHOSTS];
sem_t ghostStartSems[MAX_GHOSTS];

sfSoundBuffer* chompBuffer;
sfSound* chompSound;
sfSound* deathSound;
sfSound* eatghostSound;
bool cherrySpawnedThisLife = false;


typedef struct {
    int row;
    int col;
    bool active;
} PowerPellet;

PowerPellet powerPellets[MAX_POWER_PELLETS];
bool powerModeActive = false;
pthread_mutex_t powerModeMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t scoreMutex;
sfClock* powerModeClock;

typedef struct {
    int row;
    int col;
    sfColor color;
    sfColor originalColor;
    bool exited;
    bool hasSpeedBoost;
} Ghost;

pthread_mutex_t runningMutex;
int running = 1; 
int pacmanLives = 3;

Ghost ghosts[MAX_GHOSTS];
pthread_t ghostThreads[MAX_GHOSTS];
pthread_t gameEngineThread;

pthread_mutex_t foodMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t powerPelletMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t pacmanMutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t livesMutex = PTHREAD_MUTEX_INITIALIZER;

// Update the board initialization to match 20x25 dimensions
int board[ROWS][COLS] = {
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,1,1,1,1,0,1,1,0,1,0,1,1,1,1,1,0,1,1,1,1,0,0,1},
    {1,0,1,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1},
    {1,0,1,0,1,1,0,1,1,1,1,0,1,1,1,1,0,1,1,1,0,1,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,1,1,1,1,0,1,1,0,1,1,1,1,1,0,1,1,0,1,1,1,0,1,1},
    {1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1},
    {1,0,1,0,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0,1},
    {1,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1},
    {1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,1},
    {1,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,1},
    {1,0,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1,1,1,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,1,1,1,1,0,1,1,0,1,0,1,1,1,1,1,0,1,1,1,1,0,0,1},
    {1,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,1},
    {1,1,1,1,0,1,1,1,1,0,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}
};

typedef struct {
    int row;
    int col;
    bool active;
    sfClock* timer;
} Cherry;

Cherry cherry = {0, 0, false, NULL};

typedef struct {
    int row;
    int col;
} Food;

typedef struct {
    int row;
    int col;
    int dirRow;
    int dirCol;
} Pacman;

Food foodItems[MAX_FOOD];
int foodCount = 0;
Pacman pacman = {1, 1, 0, 0};
int score = 0;
sfRenderWindow* window;

void assignSpeedBoosts() {
    int chosen[2] = {-1, -1};
    while (chosen[0] == chosen[1]) {
        chosen[0] = rand() % MAX_GHOSTS;
        chosen[1] = rand() % MAX_GHOSTS;
    }
    ghosts[chosen[0]].hasSpeedBoost = true;
    ghosts[chosen[1]].hasSpeedBoost = true;
}
int allGhostsCompleted() {
    pthread_mutex_lock(&threadsCompletedMutex);
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (!ghostThreadsCompleted[i]) {
            pthread_mutex_unlock(&threadsCompletedMutex);
            return 0;
        }
    }
    pthread_mutex_unlock(&threadsCompletedMutex);
    return 1;
}
const int powerPelletPositions[POWER_PELLET_POSITIONS_COUNT][2] = {
    {11, 1},    // Top-left corner
    {15, 23},   // Top-right corner
    {13, 9},   // Bottom-left corner
    {3, 12}   // Bottom-right corner
};

void generatePowerPellets() {
    for (int i = 0; i < MAX_POWER_PELLETS && i < POWER_PELLET_POSITIONS_COUNT; i++) {
        int r = powerPelletPositions[i][0];
        int c = powerPelletPositions[i][1];
        if (board[r][c] == 0) {  // Only place if it's a valid position
            powerPellets[i] = (PowerPellet){r, c, true};
        }
    }
}

void generateInitialFood() {
    foodCount = 0;
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            // Skip walls, ghost house, and starting positions
            bool inGhostHouse = (r >= 10 && r <= 11 && c >= 11 && c <= 13);
            if (board[r][c] == 0 && !inGhostHouse && 
                !(r == pacman.row && c == pacman.col)) {
                // Check if this is a power pellet position
                bool isPowerPelletPos = false;
                for (int i = 0; i < POWER_PELLET_POSITIONS_COUNT; i++) {
                    if (r == powerPelletPositions[i][0] && c == powerPelletPositions[i][1]) {
                        isPowerPelletPos = true;
                        break;
                    }
                }
                if (!isPowerPelletPos && foodCount < MAX_FOOD) {
                    foodItems[foodCount++] = (Food){r, c};
                }
            }
        }
    }
}

void resetLevel() {
    // Reset Pacman position
    pacman.row = 1;
    pacman.col = 1;
    pacman.dirRow = 0;
    pacman.dirCol = 0;

    // Reset ghosts
    initializeGhosts();

    // Reset cherry for new life
    pthread_mutex_lock(&cherryMutex);
    cherry.active = false;
    cherrySpawnedThisLife = false;  // <--- Reset flag on new life
    pthread_mutex_unlock(&cherryMutex);

    // Regenerate food and power pellets
    generateInitialFood();
    generatePowerPellets();
}

void collectFood() {
    for (int i = 0; i < foodCount; i++) {
        if (foodItems[i].row == pacman.row && foodItems[i].col == pacman.col) {
            sfSound_play(chompSound);  // 🟰 just play, don't create/destroy
            for (int j = i; j < foodCount - 1; j++)
                foodItems[j] = foodItems[j + 1];
            foodCount--;
            score += 10;
            break;
        }
    }
}


void checkGhostCollision() {
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (ghosts[i].row == pacman.row && ghosts[i].col == pacman.col) {
            pthread_mutex_lock(&powerModeMutex);
            bool inPower = powerModeActive;
            pthread_mutex_unlock(&powerModeMutex);

            if (inPower) {
                // Pac-Man eats the ghost — ghost dies and respawns
                ghosts[i].row = 10;
                ghosts[i].col = 12;
                sfSound_play(eatghostSound);
                score += 100;
                return;
            } else {
                sfSound_play(deathSound);
                pacmanLives--;
                cherrySpawnedThisLife = false; 
                if (pacmanLives <= 0) {
                    running = false;
                    printf("Game Over!\n");
                } else {
                    // Reset pacman position after losing a life
                    pacman.row = 1;
                    pacman.col = 1;
                    pacman.dirRow = 0;
                    pacman.dirCol = 0;
                }
                return;
            }
        }
    }
}

void* moveGhost(void* arg) {
    Ghost* ghost = (Ghost*)arg;
    int ghostIndex = -1;
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (ghost == &ghosts[i]) {
            ghostIndex = i;
            break;
        }
    }
    sem_wait(&ghostStartSems[ghostIndex]);

    sfClock* delay = sfClock_create();
    float waitTime = 5.0f * ghostIndex;
    while (sfTime_asSeconds(sfClock_getElapsedTime(delay)) < waitTime) {
        sfSleep(sfMilliseconds(100));
    }
    sfClock_destroy(delay);

    // mark myself ready to leave
    ghost->exited = true;
    int directions[4][2] = {{-1,0}, {1,0}, {0,-1}, {0,1}}; // up, down, left, right
    int prevDir = -1;

    int delayMs;

    delayMs = 400; 

    if (ghost->hasSpeedBoost) {
        delayMs -= 200; 
    }

    
    while (1) {
        if (!ghost->exited) {
            // Wait for a unique delay for each ghost based on its index
            int ghostIndex = -1;
            for (int i = 0; i < MAX_GHOSTS; i++) {
                if (ghost == &ghosts[i]) {
                    ghostIndex = i;
                    break;
                }
            }

            // Acquire both resources in fixed order to avoid deadlock
            sem_wait(&keySemaphore);
            sem_wait(&permitSemaphore);

            ghost->exited = true;

            sem_post(&keySemaphore);
            sem_post(&permitSemaphore);

            // Exit upward from ghost house
            ghost->row--;
            sfSleep(sfMilliseconds(300));
            continue;
        }

        pthread_mutex_lock(&runningMutex);
        int isRunning = running;
        pthread_mutex_unlock(&runningMutex);
        if (!isRunning) break;

        int possibleMoves[4][2];
        int moveIndices[4];
        int moveCount = 0;

        for (int i = 0; i < 4; i++) {
            int newRow = ghost->row + directions[i][0];
            int newCol = ghost->col + directions[i][1];
            if (newRow >= 0 && newRow < ROWS &&
                newCol >= 0 && newCol < COLS &&
                board[newRow][newCol] == 0) {

                if (i != (prevDir ^ 1)) {
                    moveIndices[moveCount] = i;
                    possibleMoves[moveCount][0] = newRow;
                    possibleMoves[moveCount][1] = newCol;
                    moveCount++;
                }
            }
        }

        if (moveCount == 0) {
            for (int i = 0; i < 4; i++) {
                int newRow = ghost->row + directions[i][0];
                int newCol = ghost->col + directions[i][1];
                if (newRow >= 0 && newRow < ROWS &&
                    newCol >= 0 && newCol < COLS &&
                    board[newRow][newCol] == 0) {
                    moveIndices[moveCount] = i;
                    possibleMoves[moveCount][0] = newRow;
                    possibleMoves[moveCount][1] = newCol;
                    moveCount++;
                }
            }
        }

        if (moveCount > 0) {
            int choice = rand() % moveCount;
            int selectedDir = moveIndices[choice];
            ghost->row = possibleMoves[choice][0];
            ghost->col = possibleMoves[choice][1];
            prevDir = selectedDir;
        }

        // Handle collisions
        if (ghost->row == pacman.row && ghost->col == pacman.col) {
            pthread_mutex_lock(&powerModeMutex);
            bool inPower = powerModeActive;
            pthread_mutex_unlock(&powerModeMutex);

            if (inPower) {
                ghost->row = 5;
                ghost->col = 7;
                pthread_mutex_lock(&scoreMutex);
                score += 200;
                pthread_mutex_unlock(&scoreMutex);

            } else {
                sfSound_play(deathSound);
                pacmanLives--;
                if (pacmanLives <= 0) {
                    running = false;
                    printf("Game Over!\n");
                } else {
                    pacman.row = 1;
                    pacman.col = 1;
                    pacman.dirRow = 0;
                    pacman.dirCol = 0;
                }
            }
        }

        sfSleep(sfMilliseconds(delayMs));  // sleep according to ghost speed
    }
    if (ghostIndex >= 0) {
        pthread_mutex_lock(&threadsCompletedMutex);
        ghostThreadsCompleted[ghostIndex] = 1;
        pthread_mutex_unlock(&threadsCompletedMutex);
    }
    
    return NULL;
}

void initializeGhosts() {
    ghosts[0] = (Ghost){10, 12, sfRed, sfRed, false, false};
    ghosts[1] = (Ghost){10, 13, sfGreen, sfGreen, false, false};
    ghosts[2] = (Ghost){11, 12, sfCyan, sfCyan, false, false};
    ghosts[3] = (Ghost){11, 13, sfMagenta, sfMagenta, false, false};    
    // Initialize cherry
    cherry.active = false;
    if (!cherry.timer) {
        cherry.timer = sfClock_create();
    }
    sfClock_restart(cherry.timer);
}

void* gameEngine(void* arg) {
    sfClock* foodClock = sfClock_create();
    sfClock* pelletClock = sfClock_create();
    sfClock* moveClock = sfClock_create();
    sfClock* powerModeClock = sfClock_create();  
    while (1) {
        pthread_mutex_lock(&runningMutex);
        int isRunning = running;
        pthread_mutex_unlock(&runningMutex);
        if (!isRunning) break;

        if (foodCount == 0) {
            // All food eaten - reset level
            resetLevel();
            continue;  // Skip the rest of the loop iteration
        }
        pthread_mutex_lock(&cherryMutex);
        if (!cherry.active && !cherrySpawnedThisLife && pacmanLives > 0) {
            // Spawn cherry only once per life
            cherry.active = true;
            cherrySpawnedThisLife = true;  // <--- Mark it spawned for this life
            cherry.row = 15;
            cherry.col = 12;
            sfClock_restart(cherry.timer);
        }
        // Cherry collection check
        if (cherry.active && pacman.row == cherry.row && pacman.col == cherry.col) {
            cherry.active = false;
            score += CHERRY_POINTS;
        }
        
        // Cherry remains active until Pacman dies or eats it
        pthread_mutex_unlock(&cherryMutex);

        if (sfTime_asSeconds(sfClock_getElapsedTime(moveClock)) >= 0.3f) {
            int newRow = pacman.row + pacman.dirRow;
            int newCol = pacman.col + pacman.dirCol;
            bool inGhostHouse = (newRow >= 10 && newRow <= 11 && newCol >= 11 && newCol <= 13);

            if (newRow >= 0 && newRow < ROWS &&
                newCol >= 0 && newCol < COLS &&
                board[newRow][newCol] == 0 &&
                !inGhostHouse) {

                pacman.row = newRow;
                pacman.col = newCol;
                collectFood();

                for (int i = 0; i < MAX_POWER_PELLETS; i++) {
                    if (powerPellets[i].active &&
                        pacman.row == powerPellets[i].row &&
                        pacman.col == powerPellets[i].col) {

                        pthread_mutex_lock(&powerModeMutex);
                        powerModeActive = true;
                        sfClock_restart(powerModeClock);
                        for (int j = 0; j < MAX_GHOSTS; j++) {
                            ghosts[j].color = sfBlue;
                        }
                        pthread_mutex_unlock(&powerModeMutex);

                        powerPellets[i].active = false;
                        score += 50;
                    }
                }

                checkGhostCollision();
            }
            
            // Update power mode timer even if Pac-Man doesn't move
            pthread_mutex_lock(&powerModeMutex);
            if (powerModeActive && sfTime_asSeconds(sfClock_getElapsedTime(powerModeClock)) >= POWER_MODE_DURATION) {
                powerModeActive = false;
                for (int j = 0; j < MAX_GHOSTS; j++) {
                    ghosts[j].color = ghosts[j].originalColor;
                }
            }
            pthread_mutex_unlock(&powerModeMutex);

            sfClock_restart(moveClock);
        }

        // Always sleep to reduce CPU usage
        sfSleep(sfMilliseconds(50));
    }

    sfClock_destroy(moveClock);
    sfClock_destroy(powerModeClock);
    sem_post(&gameEngineFinished);
    pthread_mutex_lock(&threadsCompletedMutex);
    gameEngineThreadCompleted = 1;
    pthread_mutex_unlock(&threadsCompletedMutex);
    
    return NULL;
}

void showWelcomeScreen(sfRenderWindow* window, sfFont* font) {
    // Load textures
    sfTexture* pacmanTexture = sfTexture_createFromFile("assets/pacman.png", NULL);
    sfTexture* ghostTextures[4];
    ghostTextures[0] = sfTexture_createFromFile("assets/red_ghost.png", NULL);
    ghostTextures[1] = sfTexture_createFromFile("assets/blue_ghost.png", NULL);
    ghostTextures[2] = sfTexture_createFromFile("assets/pink_ghost.png", NULL);
    ghostTextures[3] = sfTexture_createFromFile("assets/orange_ghost.png", NULL);
    
    // Create sprites
    sfSprite* pacmanSprite = sfSprite_create();
    sfSprite_setTexture(pacmanSprite, pacmanTexture, sfTrue);
    sfSprite_setOrigin(pacmanSprite, (sfVector2f){16, 16});
    
    sfSprite* ghostSprites[4];
    for (int i = 0; i < 4; i++) {
        ghostSprites[i] = sfSprite_create();
        sfSprite_setTexture(ghostSprites[i], ghostTextures[i], sfTrue);
        sfSprite_setOrigin(ghostSprites[i], (sfVector2f){16, 16});
    }
    
    // Create title text
    sfText* titleText = sfText_create();
    sfText_setFont(titleText, font);
    sfText_setCharacterSize(titleText, 60);
    sfText_setString(titleText, "PAC-MAN");
    sfText_setFillColor(titleText, sfYellow);
    sfText_setOutlineColor(titleText, sfBlue);
    sfText_setOutlineThickness(titleText, 2);
    
    // Center title
    sfFloatRect titleBounds = sfText_getLocalBounds(titleText);
    sfText_setOrigin(titleText, (sfVector2f){titleBounds.width/2, titleBounds.height/2});
    sfText_setPosition(titleText, (sfVector2f){400, 100});
    
    // Create instruction text
    sfText* instructionText = sfText_create();
    sfText_setFont(instructionText, font);
    sfText_setCharacterSize(instructionText, 30);
    sfText_setString(instructionText, "Press any key to start");
    sfText_setFillColor(instructionText, sfWhite);
    
    // Center instruction
    sfFloatRect instrBounds = sfText_getLocalBounds(instructionText);
    sfText_setOrigin(instructionText, (sfVector2f){instrBounds.width/2, instrBounds.height/2});
    sfText_setPosition(instructionText, (sfVector2f){400, 500});
    
    // Create high score text
    FILE* file = fopen("highscore.txt", "r");
    int highScore = 0;
    if (file) {
        fscanf(file, "%d", &highScore);
        fclose(file);
    }
    
    char highScoreStr[50];
    sprintf(highScoreStr, "High Score: %d", highScore);
    sfText* highScoreText = sfText_create();
    sfText_setFont(highScoreText, font);
    sfText_setCharacterSize(highScoreText, 24);
    sfText_setString(highScoreText, highScoreStr);
    sfText_setFillColor(highScoreText, sfWhite);
    sfText_setPosition(highScoreText, (sfVector2f){20, 20});
    
    // Create animated elements
    sfVector2f pacmanPos = {100, 300};
    float pacmanAngle = 0;
    float pacmanSpeed = 0.2f;
    
    sfVector2f ghostPositions[4] = {
        {600, 200}, {650, 250}, {600, 300}, {650, 350}
    };
    float ghostAngles[4] = {0};
    float ghostSpeeds[4] = {0.1f, 0.25f, 0.4f, 0.55f};
    
    // Create dots for background
    sfCircleShape* dots[20];
    for (int i = 0; i < 20; i++) {
        dots[i] = sfCircleShape_create();
        sfCircleShape_setRadius(dots[i], 3);
        sfCircleShape_setFillColor(dots[i], sfWhite);
        sfCircleShape_setPosition(dots[i], 
            (sfVector2f){(float)(rand() % 800), (float)(rand() % 600)});
    }
    
    // Create clock for animations
    sfClock* clock = sfClock_create();
    sfClock* blinkClock = sfClock_create();
    bool showInstruction = true;
    
    while (1) {
        sfEvent event;
        while (sfRenderWindow_pollEvent(window, &event)) {
            if (event.type == sfEvtKeyPressed || event.type == sfEvtClosed) {
                pthread_mutex_unlock(&welcomeMutex);
                // Cleanup
                sfSprite_destroy(pacmanSprite);
                for (int i = 0; i < 4; i++) {
                    sfSprite_destroy(ghostSprites[i]);
                    sfTexture_destroy(ghostTextures[i]);
                }
                sfTexture_destroy(pacmanTexture);
                for (int i = 0; i < 20; i++) {
                    sfCircleShape_destroy(dots[i]);
                }
                sfText_destroy(titleText);
                sfText_destroy(instructionText);
                sfText_destroy(highScoreText);
                sfClock_destroy(clock);
                sfClock_destroy(blinkClock);
                return;
            }
        }
        
        // Update animations
        float deltaTime = sfTime_asSeconds(sfClock_restart(clock));
        
        // Blink instruction text
        if (sfTime_asSeconds(sfClock_getElapsedTime(blinkClock)) > 0.5f) {
            showInstruction = !showInstruction;
            sfClock_restart(blinkClock);
        }
        
        // Move Pac-Man
        pacmanPos.x += pacmanSpeed;
        pacmanAngle += deltaTime * 100;
        if (pacmanPos.x > 850) pacmanPos.x = -50;
        
        // Move ghosts
        for (int i = 0; i < 4; i++) {
            ghostPositions[i].x -= ghostSpeeds[i];
            ghostAngles[i] += deltaTime * 100;
            if (ghostPositions[i].x < -50) ghostPositions[i].x = 850;
        }
        
        // Rotate dots
        for (int i = 0; i < 20; i++) {
            sfVector2f pos = sfCircleShape_getPosition(dots[i]);
            pos.x += deltaTime * 20;
            if (pos.x > 800) pos.x = -10;
            sfCircleShape_setPosition(dots[i], pos);
        }
        
        // Render
        sfRenderWindow_clear(window, sfBlack);
        
        // Draw dots
        for (int i = 0; i < 20; i++) {
            sfRenderWindow_drawCircleShape(window, dots[i], NULL);
        }
        
        // Draw Pac-Man
        sfSprite_setPosition(pacmanSprite, pacmanPos);
        sfSprite_setRotation(pacmanSprite, pacmanAngle);
        sfRenderWindow_drawSprite(window, pacmanSprite, NULL);
        
        // Draw ghosts
        for (int i = 0; i < 4; i++) {
            sfSprite_setPosition(ghostSprites[i], ghostPositions[i]);
            sfSprite_setRotation(ghostSprites[i], ghostAngles[i]);
            sfRenderWindow_drawSprite(window, ghostSprites[i], NULL);
        }
        
        // Draw texts
        sfRenderWindow_drawText(window, titleText, NULL);
        sfRenderWindow_drawText(window, highScoreText, NULL);
        
        if (showInstruction) {
            sfRenderWindow_drawText(window, instructionText, NULL);
        }
        
        sfRenderWindow_display(window);
    }
}
void showGameOverScreen(sfRenderWindow* window, sfFont* font, int score) {
    // Load high score
    FILE* file = fopen("highscore.txt", "r");
    int highScore = 0;
    int fileExists = 0;

    if (file) {
        fileExists = 1;
        if (fscanf(file, "%d", &highScore) != 1) {
            highScore = 0;
        }
        fclose(file);
    }

    // Update high score if needed
    if (!fileExists || score > highScore) {
        file = fopen("highscore.txt", "w");
        if (file) {
            fprintf(file, "%d", score);
            fclose(file);
            highScore = score;
        }
    }

    // Load death sound
    sfSoundBuffer* deathBuffer = sfSoundBuffer_createFromFile("pacman_death.wav");
    if (deathBuffer && deathSound) {
        sfSound_setBuffer(deathSound, deathBuffer);
        sfSound_play(deathSound);
    }

    // Create game over text
    sfText* gameOverText = sfText_create();
    sfText_setFont(gameOverText, font);
    sfText_setCharacterSize(gameOverText, 72);
    sfText_setString(gameOverText, "GAME OVER");
    sfText_setFillColor(gameOverText, sfRed);
    sfText_setOutlineColor(gameOverText, sfWhite);
    sfText_setOutlineThickness(gameOverText, 2);
    
    // Center game over text
    sfFloatRect textBounds = sfText_getLocalBounds(gameOverText);
    sfText_setOrigin(gameOverText, (sfVector2f){textBounds.width/2, textBounds.height/2});
    sfText_setPosition(gameOverText, (sfVector2f){400, 150});

    // Create score text
    sfText* scoreText = sfText_create();
    sfText_setFont(scoreText, font);
    sfText_setCharacterSize(scoreText, 36);
    
    char scoreStr[100];
    sprintf(scoreStr, "Your Score: %d", score);
    sfText_setString(scoreText, scoreStr);
    sfText_setFillColor(scoreText, sfYellow);
    
    textBounds = sfText_getLocalBounds(scoreText);
    sfText_setOrigin(scoreText, (sfVector2f){textBounds.width/2, textBounds.height/2});
    sfText_setPosition(scoreText, (sfVector2f){400, 250});

    // Create high score text
    sfText* highScoreText = sfText_create();
    sfText_setFont(highScoreText, font);
    sfText_setCharacterSize(highScoreText, 36);
    
    char highScoreStr[100];
    sprintf(highScoreStr, "High Score: %d", highScore);
    sfText_setString(highScoreText, highScoreStr);
    sfText_setFillColor(highScoreText, sfCyan);
    
    textBounds = sfText_getLocalBounds(highScoreText);
    sfText_setOrigin(highScoreText, (sfVector2f){textBounds.width/2, textBounds.height/2});
    sfText_setPosition(highScoreText, (sfVector2f){400, 300});

    // Create restart instruction
    sfText* restartText = sfText_create();
    sfText_setFont(restartText, font);
    sfText_setCharacterSize(restartText, 24);
    sfText_setString(restartText, "Press any key to exit");
    sfText_setFillColor(restartText, sfWhite);
    
    textBounds = sfText_getLocalBounds(restartText);
    sfText_setOrigin(restartText, (sfVector2f){textBounds.width/2, textBounds.height/2});
    sfText_setPosition(restartText, (sfVector2f){400, 400});

    // Create blinking dots animation
    sfCircleShape* dots[20];
    for (int i = 0; i < 20; i++) {
        dots[i] = sfCircleShape_create();
        sfCircleShape_setRadius(dots[i], 3 + rand() % 5);
        sfCircleShape_setFillColor(dots[i], sfWhite);
        sfCircleShape_setPosition(dots[i], 
            (sfVector2f){(float)(rand() % 800), (float)(rand() % 600)});
    }

    // Create ghost sprites for animation
    sfTexture* ghostTexture = sfTexture_createFromFile("assets/ghost.png", NULL);
    sfSprite* ghosts[4];
    sfVector2f ghostPositions[4] = {
        {-50, 200}, {-50, 300}, {850, 200}, {850, 300}
    };
    float ghostSpeeds[4] = {100.0f, 120.0f, 90.0f, 110.0f};
    
    for (int i = 0; i < 4; i++) {
        ghosts[i] = sfSprite_create();
        if (ghostTexture) {
            sfSprite_setTexture(ghosts[i], ghostTexture, sfTrue);
        }
        sfSprite_setScale(ghosts[i], (sfVector2f){0.5f, 0.5f});
    }

    // Animation clock
    sfClock* clock = sfClock_create();
    sfClock* blinkClock = sfClock_create();
    bool showRestartText = true;
    float elapsedTime = 0;

    // Main game over loop
    while (sfRenderWindow_isOpen(window) && elapsedTime < 8.0f) {
        sfEvent event;
        while (sfRenderWindow_pollEvent(window, &event)) {
            if (event.type == sfEvtClosed || 
                (event.type == sfEvtKeyPressed && elapsedTime > 2.0f)) {
                sfRenderWindow_close(window);
                break;
            }
        }

        // Update animations
        float deltaTime = sfTime_asSeconds(sfClock_restart(clock));
        elapsedTime += deltaTime;

        // Blink restart text after 2 seconds
        if (elapsedTime > 2.0f) {
            if (sfTime_asSeconds(sfClock_getElapsedTime(blinkClock)) > 0.5f) {
                showRestartText = !showRestartText;
                sfClock_restart(blinkClock);
            }
        }

        // Move ghosts
        for (int i = 0; i < 4; i++) {
            if (i < 2) {
                ghostPositions[i].x += ghostSpeeds[i] * deltaTime;
                if (ghostPositions[i].x > 850) ghostPositions[i].x = -50;
            } else {
                ghostPositions[i].x -= ghostSpeeds[i] * deltaTime;
                if (ghostPositions[i].x < -50) ghostPositions[i].x = 850;
            }
            sfSprite_setPosition(ghosts[i], ghostPositions[i]);
        }

        // Render
        sfRenderWindow_clear(window, sfBlack);

        // Draw animated dots
        for (int i = 0; i < 20; i++) {
            if (rand() % 100 < 95) { // 95% chance to draw each dot each frame
                sfRenderWindow_drawCircleShape(window, dots[i], NULL);
            }
        }

        // Draw ghosts
        for (int i = 0; i < 4; i++) {
            sfRenderWindow_drawSprite(window, ghosts[i], NULL);
        }

        // Draw texts with animation
        if (elapsedTime > 0.5f) {
            sfRenderWindow_drawText(window, gameOverText, NULL);
        }
        if (elapsedTime > 1.0f) {
            sfRenderWindow_drawText(window, scoreText, NULL);
        }
        if (elapsedTime > 1.5f) {
            sfRenderWindow_drawText(window, highScoreText, NULL);
        }
        if (showRestartText && elapsedTime > 2.0f) {
            sfRenderWindow_drawText(window, restartText, NULL);
        }

        sfRenderWindow_display(window);
    }

    // Cleanup
    sfText_destroy(gameOverText);
    sfText_destroy(scoreText);
    sfText_destroy(highScoreText);
    sfText_destroy(restartText);
    
    for (int i = 0; i < 20; i++) {
        sfCircleShape_destroy(dots[i]);
    }
    
    for (int i = 0; i < 4; i++) {
        sfSprite_destroy(ghosts[i]);
    }
    
    if (ghostTexture) sfTexture_destroy(ghostTexture);
    if (deathSound) sfSound_destroy(deathSound);
    if (deathBuffer) sfSoundBuffer_destroy(deathBuffer);
    sfClock_destroy(clock);
    sfClock_destroy(blinkClock);
}

void drawHearts(sfRenderWindow* window, int lives, sfText* scoreText) {
    // Get the position and bounds of the score text
    sfVector2f scorePos = sfText_getPosition(scoreText);
    sfFloatRect scoreBounds = sfText_getLocalBounds(scoreText);
    
    // Calculate starting position for hearts (right after score text)
    float startX = scorePos.x + scoreBounds.width + 15; // 15px padding after score
    float startY = scorePos.y + 5; // Slightly below the text baseline
    
    // Heart size parameters
    const float heartSize = 15.0f;
    
    for (int i = 0; i < lives; i++) {
        // Calculate position for this heart
        float heartX = startX + i * (heartSize + 5); // 5px spacing between hearts
        float heartY = startY;
        
        // Create a heart shape with more points for smoother curves
        sfConvexShape* heart = sfConvexShape_create();
        sfConvexShape_setPointCount(heart, 10);
        
        // Heart shape points (mathematically defined heart curve)
        sfConvexShape_setPoint(heart, 0, (sfVector2f){heartX + heartSize * 0.5f, heartY + heartSize * 0.2f});
        sfConvexShape_setPoint(heart, 1, (sfVector2f){heartX + heartSize * 0.6f, heartY + heartSize * 0.1f});
        sfConvexShape_setPoint(heart, 2, (sfVector2f){heartX + heartSize * 0.8f, heartY + heartSize * 0.1f});
        sfConvexShape_setPoint(heart, 3, (sfVector2f){heartX + heartSize * 1.0f, heartY + heartSize * 0.3f});
        sfConvexShape_setPoint(heart, 4, (sfVector2f){heartX + heartSize * 1.0f, heartY + heartSize * 0.5f});
        sfConvexShape_setPoint(heart, 5, (sfVector2f){heartX + heartSize * 0.5f, heartY + heartSize * 0.9f});
        sfConvexShape_setPoint(heart, 6, (sfVector2f){heartX + heartSize * 0.0f, heartY + heartSize * 0.5f});
        sfConvexShape_setPoint(heart, 7, (sfVector2f){heartX + heartSize * 0.0f, heartY + heartSize * 0.3f});
        sfConvexShape_setPoint(heart, 8, (sfVector2f){heartX + heartSize * 0.2f, heartY + heartSize * 0.1f});
        sfConvexShape_setPoint(heart, 9, (sfVector2f){heartX + heartSize * 0.4f, heartY + heartSize * 0.1f});
        
        // Style the heart
        sfConvexShape_setFillColor(heart, sfRed);
        sfConvexShape_setOutlineThickness(heart, 1.5f);
        sfConvexShape_setOutlineColor(heart, sfColor_fromRGB(180, 0, 0));
        
        // Draw and clean up
        sfRenderWindow_drawConvexShape(window, heart, NULL);
        sfConvexShape_destroy(heart);
    }
}

void* uiThreadFunction(void* arg) {
    sfVideoMode mode = {COLS * TILE_SIZE + 100, ROWS * TILE_SIZE + 100, 32};
    window = sfRenderWindow_create(mode, "Pac-Man", sfResize | sfClose, NULL);
    if (!window) {
        sem_post(&uiFinishedSemaphore);
        return NULL;
    }

    sfFont* font = sfFont_createFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
    if (!font) {
        sfRenderWindow_destroy(window);
        sem_post(&uiFinishedSemaphore);
        return NULL;
    }

    sfMusic* welcomeMusic = sfMusic_createFromFile("pacman_beginning.wav");
    if (welcomeMusic) {
        sfMusic_setLoop(welcomeMusic, sfTrue);
        sfMusic_play(welcomeMusic);
    }

    showWelcomeScreen(window, font);
    if (welcomeMusic) {
        sfMusic_destroy(welcomeMusic);
    }

    eatghostSound= sfSoundBuffer_createFromFile("pacman_eatghost.wav");
    chompBuffer = sfSoundBuffer_createFromFile("pacman_chomp.wav");
    if (!chompBuffer) {
        sfRenderWindow_destroy(window);
        sem_post(&uiFinishedSemaphore);
        return NULL;
    }
    chompSound = sfSound_create();
    sfSound_setBuffer(chompSound, chompBuffer);

    sfSoundBuffer* deathBuffer = sfSoundBuffer_createFromFile("pacman_death.wav");
    if (!deathBuffer) {
        sfSound_destroy(chompSound);
        sfSoundBuffer_destroy(chompBuffer);
        sfRenderWindow_destroy(window);
        sem_post(&uiFinishedSemaphore);
        return NULL;
    }
    deathSound = sfSound_create();
    sfSound_setBuffer(deathSound, deathBuffer);

    sfText* scoreText = sfText_create();
    sfText_setFont(scoreText, font);
    sfText_setCharacterSize(scoreText, 24);
    sfText_setPosition(scoreText, (sfVector2f){20, 10});

    while (sfRenderWindow_isOpen(window)) {
        sfEvent event;
        while (sfRenderWindow_pollEvent(window, &event)) {
            if (event.type == sfEvtClosed) {
                sfRenderWindow_close(window);
            } else if (event.type == sfEvtKeyPressed) {
                pthread_mutex_lock(&pacmanMutex);
                switch (event.key.code) {
                    case sfKeyW: pacman.dirRow = -1; pacman.dirCol = 0; break;
                    case sfKeyS: pacman.dirRow = 1; pacman.dirCol = 0; break;
                    case sfKeyA: pacman.dirRow = 0; pacman.dirCol = -1; break;
                    case sfKeyD: pacman.dirRow = 0; pacman.dirCol = 1; break;
                    default: break;
                }
                pthread_mutex_unlock(&pacmanMutex);
            }
        }

        pthread_mutex_lock(&runningMutex);
        int isRunning = running;
        pthread_mutex_unlock(&runningMutex);
        if (!isRunning) {
            showGameOverScreen(window, font, score);
            sfRenderWindow_close(window);
            break;
        }

        char scoreStr[64];
        pthread_mutex_lock(&scoreMutex);
        int currentScore = score;
        pthread_mutex_unlock(&scoreMutex);
        pthread_mutex_lock(&livesMutex);
        int currentLives = pacmanLives;
        pthread_mutex_unlock(&livesMutex);
        sprintf(scoreStr, "Score: %d", currentScore);
        sfText_setString(scoreText, scoreStr);

        sfRenderWindow_clear(window, sfBlack);

        // Draw score and hearts FIRST, before other game elements
        sfRenderWindow_drawText(window, scoreText, NULL);
        drawHearts(window, currentLives, scoreText);

        // Render board
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                sfRectangleShape* tile = sfRectangleShape_create();
                sfRectangleShape_setSize(tile, (sfVector2f){TILE_SIZE, TILE_SIZE});
                sfRectangleShape_setPosition(tile, (sfVector2f){c * TILE_SIZE + 50, r * TILE_SIZE + 50});
                sfRectangleShape_setFillColor(tile, board[r][c] == 1 ? sfBlue : sfBlack);
                sfRectangleShape_setOutlineThickness(tile, 1);
                sfRectangleShape_setOutlineColor(tile, sfColor_fromRGB(30, 30, 30));
                if (r >= 10 && r <= 11 && c >= 11 && c <= 13) {
                    sfRectangleShape_setFillColor(tile, sfColor_fromRGB(50, 50, 80));
                }
                sfRenderWindow_drawRectangleShape(window, tile, NULL);
                sfRectangleShape_destroy(tile);
            }
        }
        // Draw cherry if active
if (cherry.active) {
    float centerX = cherry.col * TILE_SIZE + 50 + TILE_SIZE/2;
    float centerY = cherry.row * TILE_SIZE + 50 + TILE_SIZE/2;
    float radius = TILE_SIZE/3;
    
    // Cherry body - red circle
    sfCircleShape* cherryBody = sfCircleShape_create();
    sfCircleShape_setRadius(cherryBody, radius);
    sfCircleShape_setFillColor(cherryBody, sfRed);
    sfCircleShape_setOutlineColor(cherryBody, sfColor_fromRGB(150, 0, 0));
    sfCircleShape_setOutlineThickness(cherryBody, 1);
    sfCircleShape_setOrigin(cherryBody, (sfVector2f){radius, radius});
    sfCircleShape_setPosition(cherryBody, (sfVector2f){centerX, centerY});
    sfRenderWindow_drawCircleShape(window, cherryBody, NULL);
    
    // Cherry highlight - small white circle
    sfCircleShape* highlight = sfCircleShape_create();
    sfCircleShape_setRadius(highlight, radius/4);
    sfCircleShape_setFillColor(highlight, sfColor_fromRGB(255, 150, 150));
    sfCircleShape_setOrigin(highlight, (sfVector2f){radius/4, radius/4});
    sfCircleShape_setPosition(highlight, (sfVector2f){centerX - radius/3, centerY - radius/3});
    sfRenderWindow_drawCircleShape(window, highlight, NULL);
    
    // Cherry stem - green rectangle
    sfRectangleShape* stem = sfRectangleShape_create();
    sfRectangleShape_setSize(stem, (sfVector2f){4, 8});
    sfRectangleShape_setFillColor(stem, sfGreen);
    sfRectangleShape_setOrigin(stem, (sfVector2f){2, 8});
    sfRectangleShape_setPosition(stem, (sfVector2f){centerX, centerY - radius});
    sfRectangleShape_setRotation(stem, 20); // Slight angle
    sfRenderWindow_drawRectangleShape(window, stem, NULL);
    
    // Clean up shapes
    sfCircleShape_destroy(cherryBody);
    sfCircleShape_destroy(highlight);
    sfRectangleShape_destroy(stem);
}
        // Render food
        pthread_mutex_lock(&foodMutex);
        for (int i = 0; i < foodCount; i++) {
            sfCircleShape* food = sfCircleShape_create();
            sfCircleShape_setRadius(food, 5);
            sfCircleShape_setFillColor(food, sfWhite);
            sfCircleShape_setPosition(food, (sfVector2f){
                foodItems[i].col * TILE_SIZE + 50 + TILE_SIZE / 2 - 5,
                foodItems[i].row * TILE_SIZE + 50 + TILE_SIZE / 2 - 5
            });
            sfRenderWindow_drawCircleShape(window, food, NULL);
            sfCircleShape_destroy(food);
        }
        pthread_mutex_unlock(&foodMutex);

        // Render power pellets
        pthread_mutex_lock(&powerPelletMutex);
        for (int i = 0; i < MAX_POWER_PELLETS; i++) {
            if (powerPellets[i].active) {
                sfCircleShape* pellet = sfCircleShape_create();
                sfCircleShape_setRadius(pellet, 10);
                sfCircleShape_setFillColor(pellet, sfWhite);
                sfCircleShape_setPosition(pellet, (sfVector2f){
                    powerPellets[i].col * TILE_SIZE + 60,
                    powerPellets[i].row * TILE_SIZE + 60
                });
                sfRenderWindow_drawCircleShape(window, pellet, NULL);
                sfCircleShape_destroy(pellet);
            }
        }
        pthread_mutex_unlock(&powerPelletMutex);

        // Render ghosts
        for (int i = 0; i < MAX_GHOSTS; i++) {
            sfConvexShape* ghost = sfConvexShape_create();
            sfConvexShape_setPointCount(ghost, 7);
            float x = ghosts[i].col * TILE_SIZE + 50;
            float y = ghosts[i].row * TILE_SIZE + 50;
            float size = TILE_SIZE;

            sfConvexShape_setPoint(ghost, 0, (sfVector2f){x + size * 0.5f, y});
            sfConvexShape_setPoint(ghost, 1, (sfVector2f){x + size, y + size * 0.5f});
            sfConvexShape_setPoint(ghost, 2, (sfVector2f){x + size * 0.85f, y + size});
            sfConvexShape_setPoint(ghost, 3, (sfVector2f){x + size * 0.66f, y + size * 0.85f});
            sfConvexShape_setPoint(ghost, 4, (sfVector2f){x + size * 0.5f, y + size});
            sfConvexShape_setPoint(ghost, 5, (sfVector2f){x + size * 0.33f, y + size * 0.85f});
            sfConvexShape_setPoint(ghost, 6, (sfVector2f){x + size * 0.15f, y + size});

            pthread_mutex_lock(&powerModeMutex);
            bool isPower = powerModeActive;
            pthread_mutex_unlock(&powerModeMutex);
            sfConvexShape_setFillColor(ghost, isPower ? sfBlue : ghosts[i].color);

            sfRenderWindow_drawConvexShape(window, ghost, NULL);
            sfConvexShape_destroy(ghost);

            // Eyes
            sfCircleShape* eye1 = sfCircleShape_create();
            sfCircleShape_setRadius(eye1, 3);
            sfCircleShape_setFillColor(eye1, sfWhite);
            sfCircleShape_setPosition(eye1, (sfVector2f){x + size * 0.3f, y + size * 0.3f});
            sfRenderWindow_drawCircleShape(window, eye1, NULL);
            sfCircleShape_destroy(eye1);

            sfCircleShape* eye2 = sfCircleShape_create();
            sfCircleShape_setRadius(eye2, 3);
            sfCircleShape_setFillColor(eye2, sfWhite);
            sfCircleShape_setPosition(eye2, (sfVector2f){x + size * 0.6f, y + size * 0.3f});
            sfRenderWindow_drawCircleShape(window, eye2, NULL);
            sfCircleShape_destroy(eye2);
        }

        // Render Pacman
        pthread_mutex_lock(&pacmanMutex);
        int pacRow = pacman.row;
        int pacCol = pacman.col;
        int pacDirRow = pacman.dirRow;
        int pacDirCol = pacman.dirCol;
        pthread_mutex_unlock(&pacmanMutex);

        sfCircleShape* pac = sfCircleShape_create();
        sfCircleShape_setRadius(pac, TILE_SIZE / 2 - 4);
        sfCircleShape_setFillColor(pac, sfYellow);
        sfCircleShape_setPosition(pac, (sfVector2f){
            pacCol * TILE_SIZE + 50 + 2,
            pacRow * TILE_SIZE + 50 + 2
        });
        sfRenderWindow_drawCircleShape(window, pac, NULL);

        sfConvexShape* mouth = sfConvexShape_create();
        sfConvexShape_setPointCount(mouth, 3);
        sfVector2f center = {
            pacCol * TILE_SIZE + 50 + TILE_SIZE / 2,
            pacRow * TILE_SIZE + 50 + TILE_SIZE / 2
        };

        float mouthLength = TILE_SIZE / 2 - 4;
        sfVector2f point1, point2;

        if (pacDirRow == 0 && pacDirCol == -1) { // Left
            point1 = (sfVector2f){center.x - mouthLength, center.y - mouthLength / 2};
            point2 = (sfVector2f){center.x - mouthLength, center.y + mouthLength / 2};
        } else if (pacDirRow == 0 && pacDirCol == 1) { // Right
            point1 = (sfVector2f){center.x + mouthLength, center.y - mouthLength / 2};
            point2 = (sfVector2f){center.x + mouthLength, center.y + mouthLength / 2};
        } else if (pacDirRow == -1 && pacDirCol == 0) { // Up
            point1 = (sfVector2f){center.x - mouthLength / 2, center.y - mouthLength};
            point2 = (sfVector2f){center.x + mouthLength / 2, center.y - mouthLength};
        } else { // Down
            point1 = (sfVector2f){center.x - mouthLength / 2, center.y + mouthLength};
            point2 = (sfVector2f){center.x + mouthLength / 2, center.y + mouthLength};
        }

        sfConvexShape_setPoint(mouth, 0, center);
        sfConvexShape_setPoint(mouth, 1, point1);
        sfConvexShape_setPoint(mouth, 2, point2);
        sfConvexShape_setFillColor(mouth, sfBlack);
        sfRenderWindow_drawConvexShape(window, mouth, NULL);

        sfConvexShape_destroy(mouth);
        sfCircleShape_destroy(pac);

        sfRenderWindow_drawText(window, scoreText, NULL);
        sfRenderWindow_display(window);
    }

    showGameOverScreen(window, font, score);
    sfText_destroy(scoreText);
    sfSound_destroy(chompSound);
    sfSoundBuffer_destroy(chompBuffer);
    sfSound_destroy(deathSound);
    sfRenderWindow_destroy(window);
    sem_post(&uiFinishedSemaphore);
    pthread_mutex_lock(&threadsCompletedMutex);
    uiThreadCompleted = 1;
    pthread_mutex_unlock(&threadsCompletedMutex);
    
    return NULL;
}

int main() {
    srand(time(NULL));
    
    // Initialize synchronization primitives
    pthread_mutex_init(&threadsCompletedMutex, NULL);
    sem_init(&uiFinishedSemaphore, 0, 0);
    pthread_mutex_init(&welcomeMutex, NULL);
    pthread_mutex_init(&runningMutex, NULL);
    pthread_mutex_init(&scoreMutex, NULL);
    pthread_mutex_init(&foodMutex, NULL);
    pthread_mutex_init(&powerPelletMutex, NULL);
    pthread_mutex_init(&pacmanMutex, NULL);
    pthread_mutex_init(&livesMutex, NULL);
    pthread_mutex_init(&powerModeMutex, NULL);
    pthread_mutex_init(&cherryMutex, NULL);
    
    pthread_mutex_lock(&welcomeMutex); // Start locked

    // Initialize game state
    initializeGhosts();
    assignSpeedBoosts();
    generateInitialFood(); 
    generatePowerPellets();

    // Create UI thread first
    pthread_t uiThread;
    if (pthread_create(&uiThread, NULL, uiThreadFunction, NULL) != 0) {
        fprintf(stderr, "Failed to create UI thread\n");
        return 1;
    }

    // Wait for welcome screen to complete
    pthread_mutex_lock(&welcomeMutex);
    
    // Initialize remaining synchronization primitives
    sem_init(&keySemaphore, 0, NUM_KEYS);
    sem_init(&permitSemaphore, 0, NUM_PERMITS);
    sem_init(&gameEngineFinished, 0, 0);
    
    for (int i = 0; i < MAX_GHOSTS; i++) {
        sem_init(&ghostStartSems[i], 0, 0);
        sem_init(&ghostsFinished[i], 0, 0);
    }

    // Create game engine thread
    if (pthread_create(&gameEngineThread, NULL, gameEngine, NULL) != 0) {
        fprintf(stderr, "Failed to create game engine thread\n");
        return 1;
    }

    // Create ghost threads
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (pthread_create(&ghostThreads[i], NULL, moveGhost, &ghosts[i]) != 0) {
            fprintf(stderr, "Failed to create ghost thread %d\n", i);
            // Set running to false to signal other threads to exit
            pthread_mutex_lock(&runningMutex);
            running = 0;
            pthread_mutex_unlock(&runningMutex);
            break;
        }
        sem_post(&ghostStartSems[i]);
    }

    // Wait for UI thread to finish using mutex
    while (1) {
        pthread_mutex_lock(&threadsCompletedMutex);
        int completed = uiThreadCompleted;
        pthread_mutex_unlock(&threadsCompletedMutex);
        
        if (completed) break;
        sfSleep(sfMilliseconds(100));
    }

    // Signal all threads to exit
    pthread_mutex_lock(&runningMutex);
    running = 0;
    pthread_mutex_unlock(&runningMutex);
    
    // Wait for game engine thread
    while (1) {
        pthread_mutex_lock(&threadsCompletedMutex);
        int completed = gameEngineThreadCompleted;
        pthread_mutex_unlock(&threadsCompletedMutex);
        
        if (completed) break;
        sfSleep(sfMilliseconds(100));
    }

    // Wait for all ghost threads
    while (!allGhostsCompleted()) {
        sfSleep(sfMilliseconds(100));
    }

    // Cleanup synchronization primitives
    pthread_mutex_destroy(&threadsCompletedMutex);
    sem_destroy(&uiFinishedSemaphore);
    sem_destroy(&keySemaphore);
    sem_destroy(&permitSemaphore);
    sem_destroy(&gameEngineFinished);
    
    for (int i = 0; i < MAX_GHOSTS; i++) {
        sem_destroy(&ghostStartSems[i]);
        sem_destroy(&ghostsFinished[i]);
    }
    
    pthread_mutex_destroy(&welcomeMutex);
    pthread_mutex_destroy(&runningMutex);
    pthread_mutex_destroy(&scoreMutex);
    pthread_mutex_destroy(&foodMutex);
    pthread_mutex_destroy(&powerPelletMutex);
    pthread_mutex_destroy(&pacmanMutex);
    pthread_mutex_destroy(&livesMutex);
    pthread_mutex_destroy(&powerModeMutex);
    pthread_mutex_destroy(&cherryMutex);

    // Cleanup SFML resources if they weren't already
    if (chompSound) sfSound_destroy(chompSound);
    if (chompBuffer) sfSoundBuffer_destroy(chompBuffer);
    if (deathSound) sfSound_destroy(deathSound);
    if (powerModeClock) sfClock_destroy(powerModeClock);
    if (cherry.timer) sfClock_destroy(cherry.timer);
    
    return 0;
}
