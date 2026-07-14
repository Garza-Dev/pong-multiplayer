#include <SDL3/SDL.h>
#include <iostream>
#include <string>
#include <fstream>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <cmath>

// Cross-Platform Networking Macros
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>

// Alias Windows Types to Mac POSIX Types
#define SOCKET int
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#endif

// Network Packet Definition
// #pragma ensures no emtpy padding bytes are added across different OSs
#pragma pack(push, 1)
struct PlayerInputPacket {
    uint8_t w_pressed;
    uint8_t s_pressed;
    uint8_t is_ready;
};

struct GameStatePacket {
    float player1_y;
    float player2_y;
    float ball_x;
    float ball_y;
    int player1_score;
    int player2_score;
    int assigned_player_id;
    int match_state;
};
#pragma pack(pop)

// Local Game State
enum class ClientState {
    MAIN_MENU,
    WAITING,
    PLAYING,
    GAME_OVER
};

constexpr int WINDOW_WIDTH = 800;
constexpr int WINDOW_HEIGHT = 600;

int main(int argc, char *argv[]) {
    // Network Initialization
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed." << std::endl;
        return -1;
    }
#endif

    SOCKET clientSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "Failed to create socket." << std::endl;
#ifdef _WIN32
        WSACleanup();
#endif
        return -1;
    }
    // Make the network socket non-blocking
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(clientSocket, FIONBIO, &mode);
#else
    // On Mac/Linux, we use the File Control (fcntl) library to set the non-block flag
    const int flags = fcntl(clientSocket, F_GETFL, 0);
    fcntl(clientSocket, F_SETFL, flags | O_NONBLOCK);
#endif

    // Set up the destination server address (Localhost:9000 for now)
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(9000);

    // Read ip from config.txt
    std::string serverIP = "127.0.0.1";
    std::ifstream configFile("config.txt");

    if (configFile.is_open()) {
        std::getline(configFile, serverIP);
        configFile.close();
        std::cout << "Loaded server IP from config: " << serverIP << std::endl;
    } else {
        std::cerr << "Failed to load config file. Defaulting to localhost." << std::endl;
    }

    inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr);

    // Initialize SDL3's Video and Audio subsystem
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::cerr << "Failed to initialize SDL3: " << SDL_GetError() << std::endl;
        return -1;
    }

    // Initialize SDL3's font engine
    if (TTF_Init() == false) {
        std::cerr << "Failed to initialize TTF: " << SDL_GetError() << std::endl;
        return -1;
    }

    TTF_Font *font = TTF_OpenFont("fonts/pong_font.ttf", 36);
    if (!font) {
        std::cerr << "Failed to load font: " << SDL_GetError() << std::endl;
        return -1;
    }

    TTF_Font *smallerFont = TTF_OpenFont("fonts/pong_font.ttf", 24);
    if (!smallerFont) {
        std::cerr << "Failed to load font: " << SDL_GetError() << std::endl;
        return -1;
    }

    // Initialize SDL3's sound engine
    if (!MIX_Init()) {
        std::cerr << "Failed to initialize MIX: " << SDL_GetError() << std::endl;
        return -1;
    }

    // Open the default audio device of client
    SDL_AudioDeviceID audioDevice = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    MIX_Mixer *mixer = MIX_CreateMixerDevice(audioDevice, nullptr);
    if (!mixer) {
        std::cerr << "Failed to create MIX device: " << SDL_GetError() << std::endl;
        return -1;
    }

    // Load sound effects into memory
    MIX_Audio *paddleSFX = MIX_LoadAudio(mixer, "sounds/paddle_sfx.wav", true);
    if (!paddleSFX) {
        std::cerr << "Failed to load paddle SFX: " << SDL_GetError() << std::endl;
        return -1;
    }

    MIX_Audio *wallBounceSFX = MIX_LoadAudio(mixer, "sounds/wall_bounce_sfx.wav", true);
    if (!wallBounceSFX) {
        std::cerr << "Failed to load wall bounce SFX: " << SDL_GetError() << std::endl;
        return -1;
    }

    MIX_Audio *scoreSFX = MIX_LoadAudio(mixer, "sounds/score_sfx.wav", true);
    if (!scoreSFX) {
        std::cerr << "Failed to load score SFX: " << SDL_GetError() << std::endl;
        return -1;
    }

    MIX_Audio *bgSong = MIX_LoadAudio(mixer, "sounds/bg_song.mp3", true);
    if (!bgSong) {
        std::cerr << "Failed to load bg song: " << SDL_GetError() << std::endl;
    }

    // Pre-allocate Audio Tracks for SFX
    MIX_Track *paddleTrack = nullptr;
    if (paddleSFX) {
        paddleTrack = MIX_CreateTrack(mixer);
        MIX_SetTrackAudio(paddleTrack, paddleSFX);
    }

    MIX_Track *wallTrack = nullptr;
    if (wallBounceSFX) {
        wallTrack = MIX_CreateTrack(mixer);
        MIX_SetTrackAudio(wallTrack, wallBounceSFX);
    }

    MIX_Track *scoreTrack = nullptr;
    if (scoreSFX) {
        scoreTrack = MIX_CreateTrack(mixer);
        MIX_SetTrackAudio(scoreTrack, scoreSFX);
    }

    MIX_Track *bgSongTrack = nullptr;
    if (bgSong) {
        bgSongTrack = MIX_CreateTrack(mixer);
        MIX_SetTrackAudio(bgSongTrack, bgSong);
    }

    // Create the SDL3 window
    SDL_Window *window = SDL_CreateWindow(
        "Pong Client C++ (SDL3)",
        WINDOW_WIDTH, WINDOW_HEIGHT,
        0 // Default window flags
    );

    if (!window) {
        std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
        return -1;
    }

    // Create the hardware-accelerated renderer (NULL for default driver)
    SDL_Renderer *renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        std::cerr << "Failed to create renderer: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }

    // Define our paddle
    SDL_FRect leftPaddle = {35.0f, (WINDOW_HEIGHT / 2.0f) - 50.0f, 20.0f, 100.0f};
    SDL_FRect rightPaddle = {745.0f, (WINDOW_HEIGHT / 2.0f) - 50.0f, 20.0f, 100.0f};
    SDL_FRect ball = {390.0f, 290.0f, 20.0f, 20.0f}; // 20x20 square ball

    // Buffers for receiving data
    char recvBuffer[1024];
    sockaddr_in fromAddr{};
#ifdef _WIN32
    int fromLen = sizeof(fromAddr);
#else
    socklen_t fromLen = sizeof(fromAddr);
#endif

    // Texture Cache Setup
    SDL_Texture *p1ScoreTexture = nullptr;
    SDL_Texture *p2ScoreTexture = nullptr;
    int last_p1_score = -1;
    int last_p2_score = -1;

    SDL_FRect p1ScoreRect = {200.0f, 50.0f, 0.0f, 0.0f};
    SDL_FRect p2ScoreRect = {600.0f, 50.0f, 0.0f, 0.0f};
    SDL_Color white = {255, 255, 255, 255};


    SDL_Texture *titleTexture = nullptr;
    SDL_Texture *playTexture = nullptr;
    SDL_Texture *waitTexture = nullptr;
    SDL_Texture *quitTexture = nullptr;
    SDL_Texture *winTexture = nullptr;
    SDL_Texture *loseTexture = nullptr;

    SDL_FRect titleRect = {0.0f, 150.0f, 0.0f, 0.0f};
    SDL_FRect waitRect = { 0.0f, 500.0f, 0.0f, 0.0f };
    SDL_FRect playRect = {0.0f, 300.0f, 0.0f, 0.0f};
    SDL_FRect quitRect = {0.0f, 400.0f, 0.0f, 0.0f};
    SDL_FRect endRect = { 0.0f, 150.0f, 0.0f, 0.0f };

    // Render the static Title
    SDL_Surface *titleSurf = TTF_RenderText_Solid(font, "Pong with Friends!", 0, white);
    if (titleSurf) {
        titleTexture = SDL_CreateTextureFromSurface(renderer, titleSurf);
        titleRect.w = static_cast<float>(titleSurf->w);
        titleRect.h = static_cast<float>(titleSurf->h);
        titleRect.x = (WINDOW_WIDTH - titleRect.w) / 2.0f;
        SDL_DestroySurface(titleSurf);
    }

    // Render the static Win text
    SDL_Surface *winSurf = TTF_RenderText_Solid(font, "You Win!", 0, white);
    if (winSurf) {
        winTexture = SDL_CreateTextureFromSurface(renderer, winSurf);
        endRect.w = static_cast<float>(winSurf->w);
        endRect.h = static_cast<float>(winSurf->h);
        endRect.x = (WINDOW_WIDTH - endRect.w) / 2.0f; // Centered
        SDL_DestroySurface(winSurf);
    }

    // Render the static Lose text
    SDL_Surface *loseSurf = TTF_RenderText_Solid(font, "You lose.", 0, white);
    if (loseSurf) {
        loseTexture = SDL_CreateTextureFromSurface(renderer, loseSurf);
        endRect.w = static_cast<float>(loseSurf->w);
        endRect.h = static_cast<float>(loseSurf->h);
        endRect.x = (WINDOW_WIDTH - endRect.w) / 2.0f;
        SDL_DestroySurface(loseSurf);
    }

    // Render the static Wait text
    SDL_Surface *waitSurf = TTF_RenderText_Solid(smallerFont, "Waiting for Opponent...", 0, white);
    if (waitSurf) {
        waitTexture = SDL_CreateTextureFromSurface(renderer, waitSurf);
        waitRect.w = static_cast<float>(waitSurf->w);
        waitRect.h = static_cast<float>(waitSurf->h);
        waitRect.x = (WINDOW_WIDTH - waitRect.w) / 2.0f; // Centered
        SDL_DestroySurface(waitSurf);
    }

    // Sound Delta Detection Variables for Physics Sounds
    float last_ball_x = 390.0f;
    float last_ball_y = 290.0f;
    float last_ball_dx = 0.0f; // Velocity X
    float last_ball_dy = 0.0f; // Velocity Y

    // Main Menu Setup
    int currentMenuOption = 0; // 0 = Play, 1 = Quit
    int lastMenuOption = -1; // Triggers text generation on the first frame
    int my_player_id = 0;

    // Game State initialization
    ClientState currentState = ClientState::MAIN_MENU;

    // Start background music
    if (bgSongTrack) MIX_PlayTrack(bgSongTrack, -1);

    // The main loop
    bool isRunning = true;
    SDL_Event event;

    while (isRunning) {
        // Background music
        // if (bgSongTrack) MIX_PlayTrack(bgSongTrack, 0);

        // Input handling
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                isRunning = false;
            }

            // Menu input [Discrete input]
            if (currentState == ClientState::MAIN_MENU) {
                if (event.type == SDL_EVENT_KEY_DOWN) {
                    if (event.key.key == SDLK_W) {
                        currentMenuOption = 0; // Move to Play
                        if (paddleTrack) MIX_PlayTrack(paddleTrack, 0);
                    }
                    else if (event.key.key == SDLK_S) {
                        currentMenuOption = 1; // Move to Quit
                        if (paddleTrack) MIX_PlayTrack(paddleTrack, 0);
                    }
                    else if (event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER) {
                        if (scoreTrack) MIX_PlayTrack(scoreTrack, 0);

                        if (currentMenuOption == 0) {
                            // Tell the server we are ready! (w=0, s=0, is_ready=1)
                            PlayerInputPacket readyPacket = {0, 0, 1};
                            sendto(clientSocket, (const char *)&readyPacket, sizeof(PlayerInputPacket), 0,
                                   reinterpret_cast<sockaddr *>(&serverAddr), sizeof(serverAddr));

                            // Wait for the Server to start the game!
                            currentState = ClientState::WAITING;
                        }
                        else if (currentMenuOption == 1) {
                            isRunning = false; // Shut down engine!
                        }
                    }
                }
            }

            // Game Over Input
            if (currentState == ClientState::GAME_OVER) {
                if (event.type == SDL_EVENT_KEY_DOWN) {
                    if (event.key.key == SDLK_W) {
                        currentMenuOption = 0; // Move to Play
                        if (paddleTrack) MIX_PlayTrack(paddleTrack, 0);
                    }
                    else if (event.key.key == SDLK_S) {
                        currentMenuOption = 1; // Move to Quit
                        if (paddleTrack) MIX_PlayTrack(paddleTrack, 0);
                    }
                    else if (event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER) {
                        if (scoreTrack) MIX_PlayTrack(scoreTrack, 0);

                        if (currentMenuOption == 0) {
                            // Tell the server we are ready! (w=0, s=0, is_ready=1)
                            PlayerInputPacket readyPacket = {0, 0, 1};
                            sendto(clientSocket, (const char *)&readyPacket, sizeof(PlayerInputPacket), 0,
                                   reinterpret_cast<sockaddr *>(&serverAddr), sizeof(serverAddr));

                            // Wait for the Server to start the game!
                            currentState = ClientState::WAITING;
                        }
                        else if (currentMenuOption == 1) {
                            isRunning = false; // Shut down engine!
                        }
                    }
                }
            }
        }

        // Grab the native state of the keyboard [Continuous input]
        const bool *keyboardState = SDL_GetKeyboardState(nullptr);

        // Clear the screen with a black color
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
        SDL_RenderClear(renderer);


        // Download Data (Receive State)
        // We use a while loop here to "drain" the socket. If 3 packets arrived
        // since our last frame, we want to read all of them and use the newest one!
        while (true) {
            const int bytesReceived = static_cast<int>(recvfrom(clientSocket, recvBuffer, sizeof(recvBuffer), 0,
                                                                reinterpret_cast<sockaddr *>(&fromAddr),
                                                                &fromLen));

            if (bytesReceived == SOCKET_ERROR) {
                // Because the socket is non-blocking, it throws an error when empty.
                // We just break out of the while loop and move on to rendering!
                break;
            }

            if (bytesReceived == sizeof(GameStatePacket)) {
                const auto *state = reinterpret_cast<GameStatePacket *>(recvBuffer);

                // Grab our identity from server!
                my_player_id = state->assigned_player_id;

                // OVERWRITE the local paddle position with the authoritative server position!
                leftPaddle.y = state->player1_y;
                rightPaddle.y = state->player2_y;
                ball.x = state->ball_x;
                ball.y = state->ball_y;

                // Delta Detection for Bounce Sounds
                float current_dx = state->ball_x - last_ball_x;
                float current_dy = state->ball_y - last_ball_y;

                // Guard clause: Ignore "teleports". When a player scores, the ball resets to the center.
                // It instantly travels hundreds of pixels. We don't want to play a bounce sound for a teleport!
                if (std::abs(current_dx) > 0.01f && std::abs(current_dx) < 50.0f) {
                    // If the X direction flipped, it bounced off a paddle!
                    if ((current_dx > 0 && last_ball_dx < 0) || (current_dx < 0 && last_ball_dx > 0)) {
                        if (paddleTrack) {
                            MIX_PlayTrack(paddleTrack, 0);
                        }
                    }
                }

                if (std::abs(current_dy) > 0.01f && std::abs(current_dy) < 50.0f) {
                    // If the Y direction flipped, it bounced off the top/bottom wall!
                    if ((current_dy > 0 && last_ball_dy < 0) || (current_dy < 0 && last_ball_dy > 0)) {
                        if (wallTrack) {
                            MIX_PlayTrack(wallTrack, 0);
                        }
                    }
                }

                // Save the position for the next frame's comparison
                last_ball_dx = current_dx;
                last_ball_dy = current_dy;
                last_ball_x = state->ball_x;
                last_ball_y = state->ball_y;


                // Only rebuild Player 1's texture if the score actually changed!
                if (state->player1_score != last_p1_score) {
                    // Play score sound effect!
                    if (scoreSFX && last_p1_score != -1) {
                        // Prevent playing sound on the very first boot
                        if (scoreTrack) {
                            MIX_PlayTrack(scoreTrack, 0);
                        }
                    }

                    if (p1ScoreTexture) SDL_DestroyTexture(p1ScoreTexture); // Destroy the old one

                    std::string scoreText = std::to_string(state->player1_score);
                    SDL_Surface *surface = TTF_RenderText_Solid(font, scoreText.c_str(), 0, white);
                    p1ScoreTexture = SDL_CreateTextureFromSurface(renderer, surface);

                    p1ScoreRect.w = static_cast<float>(surface->w);
                    p1ScoreRect.h = static_cast<float>(surface->h);

                    SDL_DestroySurface(surface); // We don't need the CPU surface after making the GPU texture
                    last_p1_score = state->player1_score;
                }

                // Do the exact same check for Player 2
                if (state->player2_score != last_p2_score) {
                    // Play score sound effect!
                    if (scoreSFX && last_p2_score != -1) {
                        // Prevent playing sound on the very first boot
                        if (scoreTrack) {
                            MIX_PlayTrack(scoreTrack, 0);
                        }
                    }

                    if (p2ScoreTexture) SDL_DestroyTexture(p2ScoreTexture);

                    std::string scoreText = std::to_string(state->player2_score);
                    SDL_Surface *surface = TTF_RenderText_Solid(font, scoreText.c_str(), 0, white);
                    p2ScoreTexture = SDL_CreateTextureFromSurface(renderer, surface);

                    p2ScoreRect.w = static_cast<float>(surface->w);
                    p2ScoreRect.h = static_cast<float>(surface->h);

                    SDL_DestroySurface(surface);
                    last_p2_score = state->player2_score;
                }

                // If we are waiting, and the server says GO, start playing!
                if (currentState == ClientState::WAITING && state->match_state == 1) {
                    currentState = ClientState::PLAYING;

                    if (scoreTrack) MIX_PlayTrack(scoreTrack, 0);
                }
                // If we are playing, and the server says STOP, show the Game Over screen!
                else if (currentState == ClientState::PLAYING && state->match_state == 2) {
                    last_p1_score = state->player1_score;
                    last_p2_score = state->player2_score;

                    currentState = ClientState::GAME_OVER;
                    lastMenuOption = -1; // Invalidate UI cache
                }
            }
        }

        switch (currentState) {
            case ClientState::MAIN_MENU:
            case ClientState::GAME_OVER: {
                if (currentMenuOption != lastMenuOption) {
                    if (playTexture) SDL_DestroyTexture(playTexture);
                    if (quitTexture) SDL_DestroyTexture(quitTexture);

                    std::string playStr = (currentMenuOption == 0) ? (currentState == ClientState::MAIN_MENU ? "> Play Game <" : "> Play Again <") : (currentState == ClientState::MAIN_MENU ? "  Play Game  " : "  Play Again  ");
                    std::string quitStr = (currentMenuOption == 1) ? "> Quit <" : "  Quit  ";

                    SDL_Surface *pSurf = TTF_RenderText_Solid(font, playStr.c_str(), 0, white);
                    playTexture = SDL_CreateTextureFromSurface(renderer, pSurf);
                    playRect.w = static_cast<float>(pSurf->w);
                    playRect.h = static_cast<float>(pSurf->h);
                    playRect.x = (WINDOW_WIDTH - playRect.w) / 2.0f;
                    SDL_DestroySurface(pSurf);

                    SDL_Surface *qSurf = TTF_RenderText_Solid(font, quitStr.c_str(), 0, white);
                    quitTexture = SDL_CreateTextureFromSurface(renderer, qSurf);
                    quitRect.w = static_cast<float>(qSurf->w);
                    quitRect.h = static_cast<float>(qSurf->h);
                    quitRect.x = (WINDOW_WIDTH - quitRect.w) / 2.0f;
                    SDL_DestroySurface(qSurf);

                    lastMenuOption = currentMenuOption;
                }
                break;
            }
            case ClientState::WAITING: {
                break;
            }
            case ClientState::PLAYING: {
                PlayerInputPacket input = {0, 0, 0};
                if (keyboardState[SDL_SCANCODE_W]) input.w_pressed = 1;
                if (keyboardState[SDL_SCANCODE_S]) input.s_pressed = 1;
                sendto(clientSocket, (const char *) &input, sizeof(PlayerInputPacket), 0,
                       reinterpret_cast<sockaddr *>(&serverAddr), sizeof(serverAddr));
                break;
            }
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
        SDL_RenderClear(renderer);

        // 2. Draw Menus OR Game Over Screens
        if (currentState == ClientState::MAIN_MENU || currentState == ClientState::GAME_OVER) {
            SDL_FRect menuBox = {150.0f, 250.0f, 500.0f, 225.0f};
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, SDL_ALPHA_OPAQUE);
            SDL_RenderRect(renderer, &menuBox);

            if (playTexture) SDL_RenderTexture(renderer, playTexture, nullptr, &playRect);
            if (quitTexture) SDL_RenderTexture(renderer, quitTexture, nullptr, &quitRect);

            if (currentState == ClientState::MAIN_MENU) {
                if (titleTexture) SDL_RenderTexture(renderer, titleTexture, nullptr, &titleRect);
            } else {
                int winner_id = (last_p1_score >= 7) ? 1 : 2;
                if (my_player_id == winner_id) {
                    if (winTexture) SDL_RenderTexture(renderer, winTexture, nullptr, &endRect);
                } else {
                    if (loseTexture) SDL_RenderTexture(renderer, loseTexture, nullptr, &endRect);
                }
            }
        }

        // 3. Draw Game Board (Visible in BOTH Playing and Waiting!)
        if (currentState == ClientState::PLAYING || currentState == ClientState::WAITING) {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, SDL_ALPHA_OPAQUE);

            // Dashed line at the center
            for (float y = 10.0f; y < WINDOW_HEIGHT; y += 30.0f) {
                // A dash that is 4px wide and 15px tall, perfectly centered horizontally
                SDL_FRect dash = { (WINDOW_WIDTH / 2.0f) - 2.0f, y, 4.0f, 15.0f };
                SDL_RenderFillRect(renderer, &dash);
            }

            SDL_RenderFillRect(renderer, &leftPaddle);
            SDL_RenderFillRect(renderer, &rightPaddle);
            SDL_RenderFillRect(renderer, &ball);

            if (p1ScoreTexture) SDL_RenderTexture(renderer, p1ScoreTexture, nullptr, &p1ScoreRect);
            if (p2ScoreTexture) SDL_RenderTexture(renderer, p2ScoreTexture, nullptr, &p2ScoreRect);
        }

        // 4. Draw Waiting Overlay (Layered on top of the Game Board)
        if (currentState == ClientState::WAITING) {
            if (waitTexture) SDL_RenderTexture(renderer, waitTexture, nullptr, &waitRect);
        }

        // Present the rendered frame to the screen
        SDL_RenderPresent(renderer);

        // Delay to limit the frame rate (optional)
        SDL_Delay(16); // Roughly 60 FPS
    }

    // Cleanup memory and resources
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);

    // UI Cleanup
    TTF_CloseFont(font);
    TTF_CloseFont(smallerFont);
    if (titleTexture) SDL_DestroyTexture(titleTexture);
    if (playTexture) SDL_DestroyTexture(playTexture);
    if (waitTexture) SDL_DestroyTexture(waitTexture);
    if (quitTexture) SDL_DestroyTexture(quitTexture);
    if (winTexture) SDL_DestroyTexture(winTexture);
    if (loseTexture) SDL_DestroyTexture(loseTexture);
    if (p1ScoreTexture) SDL_DestroyTexture(p1ScoreTexture);
    if (p2ScoreTexture) SDL_DestroyTexture(p2ScoreTexture);
    TTF_Quit();

    // Audio Cleanup
    // Destroy the Tracks
    if (paddleTrack) MIX_DestroyTrack(paddleTrack);
    if (wallTrack) MIX_DestroyTrack(wallTrack);
    if (scoreTrack) MIX_DestroyTrack(scoreTrack);
    if (bgSongTrack) MIX_DestroyTrack(bgSongTrack);

    // Destroy the Audio Data
    if (paddleSFX) MIX_DestroyAudio(paddleSFX);
    if (wallBounceSFX) MIX_DestroyAudio(wallBounceSFX);
    if (scoreSFX) MIX_DestroyAudio(scoreSFX);
    if (bgSong) MIX_DestroyAudio(bgSong);

    // Shut down the audio engine
    MIX_DestroyMixer(mixer);
    SDL_CloseAudioDevice(audioDevice);

    // Shut down the core engine
    SDL_Quit();

    closesocket(clientSocket);
#ifdef _WIN32
    WSACleanup();
#endif

    return 0;
}
