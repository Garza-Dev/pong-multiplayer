#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>

// Link with ws2_32.lib
#pragma comment(lib, "ws2_32.lib")

const int PORT = 8080;
const int BUFFER_SIZE = 1024; // Buffer size for receiving data

int main() {
	// Initialize Winsock (Version 2.2)
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
		std::cerr << "WSAStartup failed: " << WSAGetLastError() << std::endl;
		return 1;
	}

	// Create a UDP socket
	SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);
	if (serverSocket == INVALID_SOCKET) {
		std::cerr << "Socket creation failed: " << WSAGetLastError() << std::endl;
		WSACleanup();
		return 1;
	}

	// Bind the socket to the specified port and IP address
	sockaddr_in serverAddr;
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(PORT); // Bind to the specified port (htons converts to network byte order)
	serverAddr.sin_addr.s_addr = INADDR_ANY; // Bind to all available interfaces

	if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
		std::cerr << "Bind failed: " << WSAGetLastError() << std::endl;
		closesocket(serverSocket);
		WSACleanup();
		return 1;
	}

	std::cout << ">>> Pong Server Booted! <<<" << std::endl;
	std::cout << "Listening for UDP packets on port " << PORT << "..." << std::endl;

	// Main loop to receive and respond to UDP packets
	char buffer[BUFFER_SIZE];
	sockaddr_in clientAddr;
	int clientAddrLen = sizeof(clientAddr);

	while (true) {
		int bytesReceived = recvfrom(serverSocket, buffer, BUFFER_SIZE - 1, 0, (sockaddr*)&clientAddr, &clientAddrLen);

		if (bytesReceived != SOCKET_ERROR) {
			// Null-terminate the received data so we can treat it as a string
			buffer[bytesReceived] = '\0';

			// Extract the client's IP address and port
			char clientIP[INET_ADDRSTRLEN];
			inet_ntop(AF_INET, &(clientAddr.sin_addr), clientIP, INET_ADDRSTRLEN);

			// Log the received message and client information
			std::cout << "Received from " << clientIP << ":" << ntohs(clientAddr.sin_port) << " - " << buffer << std::endl;
		}
	}

	// Cleanup
	closesocket(serverSocket);
	WSACleanup();

	return 0;
}