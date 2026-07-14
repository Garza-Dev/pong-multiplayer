#include <iostream>
#include <chrono>
#include <thread>

// Cross-Platform Networking Macros
#ifdef _WIN32
	#include <winsock2.h>
	#include <ws2tcpip.h>
#else
	#include <sys/socket.h>
	#include <netinet/in.h>
	#include <arpa/inet.h>
	#include <unistd.h>
	#include <fcntl.h>

	#define SOCKET int
	#define INVALID_SOCKET (-1)
	#define SOCKET_ERROR (-1)
	#define closesocket close
#endif

// Network Packets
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

int main() {
	// Network Initialization
#ifdef _WIN32
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
		std::cerr << "WSAStartup failed." << std::endl;
		return -1;
	}
#endif

	const SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);
	if (serverSocket == INVALID_SOCKET) {
		std::cerr << "Error creating socket." << std::endl;
#ifdef _WIN32
		WSACleanup();
#endif
		return -1;
	}

	// Bind the server socket to the specified port and IP address
	sockaddr_in serverAddr{};
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_addr.s_addr = INADDR_ANY; // Listen on all network interfaces
	serverAddr.sin_port = htons(9000);

	if (bind(serverSocket, reinterpret_cast<sockaddr *>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
		std::cerr << "Bind failed." << std::endl;
		closesocket(serverSocket);
#ifdef _WIN32
		WSACleanup();
#endif
		return -1;
	}

#ifdef _WIN32
	u_long mode = 1;
	ioctlsocket(serverSocket, FIONBIO, &mode);
#else
	int flags = fcntl(serverSocket, F_GETFL, 0);
	fcntl(serverSocket, F_SETFL, flags | O_NONBLOCK);
#endif

	std::cout << ">>> Pong Server Booted! <<<" << std::endl;
	std::cout << "Listening for UDP packets on port 9000..." << std::endl;

	// Main loop to receive and respond to UDP packets
	char buffer[1024];
	sockaddr_in player1_addr{};
	player1_addr.sin_port = 0;

	sockaddr_in player2_addr{};
	player2_addr.sin_port = 0;

	sockaddr_in clientAddr{};
	clientAddr.sin_port = 0;

	// Mac uses socklen_t, Windows uses int for address length
#ifdef _WIN32
	int clientAddrLen = sizeof(clientAddr);
#else
	socklen_t clientAddrLen = sizeof(clientAddr);
#endif

	// The authoritative Game State
	float player1_y = 250.0f; // Start in the middle of our 600px tall window
	float player2_y = 250.0f;
	float ball_x = 390.0f;
	float ball_y = 290.0f;
	float ball_vel_x = 5.0f; // 5 pixels per tick
	float ball_vel_y = 5.0f;
	int player1_score = 0;
	int player2_score = 0;
	bool player1_is_ready = false;
	bool player2_is_ready = false;
	int current_match_state = 0; // (Waiting)

	bool ball_in_play = false;
	bool isRunning = true;
	while (isRunning) {
		while (true) {
			const int bytesReceived = static_cast<int>(recvfrom(serverSocket, buffer, sizeof(buffer), 0,
				reinterpret_cast<sockaddr*>(&clientAddr), &clientAddrLen));

			if (bytesReceived == SOCKET_ERROR) {
				break; // No waiting for packets, move on to physics.
			}

			// Player Input [Deserialization]
			if (bytesReceived == sizeof(PlayerInputPacket)) {
				// Re-cast the raw char buffer back into our C++ struct!
				const auto* input = reinterpret_cast<PlayerInputPacket *>(buffer);

				// Match packets to players IP and Port
				bool isPlayer1 = (player1_addr.sin_port != 0 &&
					player1_addr.sin_addr.s_addr == clientAddr.sin_addr.s_addr &&
					player1_addr.sin_port == clientAddr.sin_port);

				bool isPlayer2 = (player2_addr.sin_port != 0 &&
					player2_addr.sin_addr.s_addr == clientAddr.sin_addr.s_addr &&
					player2_addr.sin_port == clientAddr.sin_port);

				// New players assignment
				if (!isPlayer1 && !isPlayer2) {
					if (player1_addr.sin_port == 0) {
						player1_addr = clientAddr;
						isPlayer1 = true;
						std::cout << "Player 1 joined the lobby!" << std::endl;
					} else if (player2_addr.sin_port == 0) {
						player2_addr = clientAddr;
						isPlayer2 = true;
						std::cout << "Player 2 joined the lobby!" << std::endl;
					}
				}

				// Route the correct inputs based on authoritative server logic
				if (isPlayer1) {
					if (input->is_ready == 1) { player1_is_ready = true; }
					if (input->w_pressed) {
						player1_y -= 5.0f;
						if (current_match_state == 1) ball_in_play = true;
					}
					if (input->s_pressed) {
						player1_y += 5.0f;
						if (current_match_state == 1) ball_in_play = true;
					}
				} else if (isPlayer2) {
					if (input->is_ready == 1) { player2_is_ready = true; }
					if (input->w_pressed) {
						player2_y -= 5.0f;
						if (current_match_state == 1) ball_in_play = true;
					}
					if (input->s_pressed) {
						player2_y += 5.0f;
						if (current_match_state == 1) ball_in_play = true;
					}
				}

				// Player collision with walls
				if (player1_y < 0.0f)  player1_y = 0.0f;
				if (player1_y > 500.0f) player1_y = 500.0f;

				if (player2_y < 0.0f)  player2_y = 0.0f;
				if (player2_y > 500.0f) player2_y = 500.0f;
			}
		}

		// Match State Director
		if (current_match_state == 0 || current_match_state == 2) {

			// If both players clicked Play/Play Again
			if (player1_is_ready && player2_is_ready) {
				std::cout << "Both players ready! Starting match..." << std::endl;

				// Reset the board
				player1_score = 0;
				player2_score = 0;
				ball_x = 390.0f;
				ball_y = 290.0f;
				ball_vel_x = 5.0f;
				ball_vel_y = 5.0f;

				// Flip the server state to PLAYING!
				current_match_state = 1;

				// Reset ready flags so they can be used again next match
				player1_is_ready = false;
				player2_is_ready = false;
			}
		}

		// Game Physics
		if (ball_in_play) {
			ball_x += ball_vel_x;
			ball_y += ball_vel_y;

			// Collide with top and bottom walls
			if (ball_y <= 0.0f || ball_y >= 580.0f) {
				ball_vel_y = -ball_vel_y;
			}

			// Collide with paddles
			// Player 1 paddle_x is 35.0f with width of 20.0f SDL3 is a top-left origin coordinate system
			// meaning the right edge is at 35.0f + 20.0f = 55.0f
			// Check collision against 'face' of paddle
			if (ball_x <= 55.0f && ball_x >= 35.0f) {
				// Check collision against the full height of the paddle
				// Ball bottom (ball_y + 20.0f) must be below paddle top, and Ball top (ball_y) must be above paddle bottom
				if (ball_y + 20.0f >= player1_y && ball_y <= player1_y + 100.0f) {
					ball_x = 55.0f;

					// Flip and accelerate
					ball_vel_x = ball_vel_x * -1;
					ball_vel_x += 0.5f;

					// Speed Cap! Don't let it go faster than 15.0f
					if (ball_vel_x > 15.0f) ball_vel_x = 15.0f;
				}
			}

			// Player 2 paddle_x is 745.0f with width of 20.0f [spans from 735.0f to 755.0f]
			// Check collision against 'face' of paddle and full height [100.0f] of current y position's paddle
			// Right paddle left-edge is at X: 745.0f
			// The ball's right edge is ball_x + 20.0f
			if (ball_x + 20.0f >= 745.0f && ball_x <= 765.0f) {
				if (ball_y + 20.0f >= player2_y && ball_y <= player2_y + 100.0f) {
					ball_x = 725.0f;    // Push the ball just outside the paddle (745.0f - 20.0f ball width)

					// Flip and accelerate
					ball_vel_x = ball_vel_x * -1;
					ball_vel_x -= 0.5f;

					// Speed Cap! Don't let it go faster than -15.0f
					if (ball_vel_x < -15.0f) ball_vel_x = -15.0f;
				}
			}

			// If ball files past the left paddle, Player 2 scores!
			if (ball_x <= 0.0f) {
				player2_score++;

				// Reset ball to center
				ball_x = 390.0f;
				ball_y = 290.0f;

				if (player2_score >= 7) {
					ball_vel_x = 0.0f;
					ball_in_play = false;
					current_match_state = 2; // GAME OVER STATE
				}
				else {
					// Serve ball toward player 2
					ball_vel_x = 5.0f;
					ball_in_play = false;
				}
			}

			// If ball files past the right paddle, Player 1 scores!
			if (ball_x >= 800.0f) {
				player1_score++;

				// Reset ball to center
				ball_x = 390.0f;
				ball_y = 290.0f;

				if (player1_score >= 7) {
					ball_vel_x = 0.0f;
					ball_in_play = false;
					current_match_state = 2; // GAME OVER STATE
				}
				else {
					// Serve ball toward player 1
					ball_vel_x = -5.0f;
					ball_in_play = false;
				}
			}
		}

		// Send the data back to the clients
		GameStatePacket state = {
			player1_y, player2_y, ball_x, ball_y, player1_score, player2_score, 0, current_match_state
		};

		if (player1_addr.sin_port != 0) {
			state.assigned_player_id = 1;
			sendto(serverSocket, reinterpret_cast<const char*>(&state), sizeof(GameStatePacket), 0,
				reinterpret_cast<sockaddr*>(&player1_addr), sizeof(player1_addr));
		}

		if (player2_addr.sin_port != 0) {
			state.assigned_player_id = 2;
			sendto(serverSocket, reinterpret_cast<const char*>(&state), sizeof(GameStatePacket), 0,
				reinterpret_cast<sockaddr*>(&player2_addr), sizeof(player2_addr));
		}

		// Tick Rate (~60 TPS)
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
	}

	// Cleanup
	closesocket(serverSocket);
#ifdef _WIN32
	WSACleanup();
#endif

	return 0;
}