#include <SDL3/SDL.h>
#include <iostream>

const int WINDOW_WIDTH = 800;
const int WINDOW_HEIGHT = 600;

int main(int argc, char* argv[]) {
	// Initialize SDL3's Video subsystem
	if (!SDL_Init(SDL_INIT_VIDEO)) {
		std::cerr << "Failed to initialize SDL3: " << SDL_GetError() << std::endl;
		return -1;
	}

	// Create the SDL3 window
	SDL_Window* window = SDL_CreateWindow(
		"Pong Client C++ (SDL3)", 
		WINDOW_WIDTH, WINDOW_HEIGHT, 
		0 // Default window flags
	);

	if (!window) {
		std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
		return -1;
	}

	// Create the hardware-accelerated renderer (NULL for default driver)
	SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);
	if (!renderer) {
		std::cerr << "Failed to create renderer: " << SDL_GetError() << std::endl;
		SDL_DestroyWindow(window);
		SDL_Quit();
		return -1;
	}

	// Define our paddle 
	SDL_FRect leftPaddle = { 35.0f, (WINDOW_HEIGHT / 2.0f) - 50.0f, 20.0f, 100.0f };

	// The main loop
	bool isRunning = true;
	SDL_Event event;

	while (isRunning) {
		// Input handling
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_QUIT) {
				isRunning = false;
			}
		}

		// Update phase
		// This is where the network UDP packets will eventually be processed to update the paddle's position

		// Render phase
		// Clear the screen with a black color
		SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
		SDL_RenderClear(renderer);

		// Set the draw color to white for the paddle
		SDL_SetRenderDrawColor(renderer, 255, 255, 255, SDL_ALPHA_OPAQUE);

		// Draw the left paddle
		SDL_RenderFillRect(renderer, &leftPaddle);

		// Present the rendered frame to the screen
		SDL_RenderPresent(renderer);

		// Delay to limit the frame rate (optional)
		SDL_Delay(16); // Roughly 60 FPS
	}

	// Cleanup memory and resources
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	SDL_Quit();

	return 0;
}