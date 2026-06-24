# Bare-Metal Multiplayer Pong Architecture

## Overview
This project is a custom-built, full-stack multiplayer game architecture designed from scratch to demonstrate a deep understanding of low-level network programming, memory management, and concurrent microservices. Rather than relying on commercial game engines (like Unreal or Unity) or high-level multiplayer APIs, this ecosystem utilizes a strict **Authoritative Server Model** built entirely in raw C++ and Go. 

The repository is structured as a monorepo containing three distinct, interoperable components: a Go-based WebSocket Matchmaker, a headless C++ UDP Game Server, and a lightweight C++ SDL3 Game Client.

## System Architecture & Technologies

### 1. The Matchmaking Microservice (Go)
The entry point for players, handling asynchronous queueing and connection handoffs before the physical game simulation begins.
* **Language:** Golang
* **Networking:** WebSockets (`github.com/coder/websocket`) and HTTP REST.
* **Technical Highlights:**
  * **Actor-Model Concurrency:** Utilizes Go channels and Goroutines to manage a thread-safe, strict FIFO matchmaking queue, completely eliminating race conditions during simultaneous player connections/disconnections.
  * **Memory-Safe Slice Operations:** Implements explicit pointer nullification during queue slice extraction (`O(n)` array shifts) to prevent memory leaks in the garbage collector during high-volume player churn.
  * **Asynchronous I/O:** Dedicated Read/Write Goroutines paired with Keep-Alive contexts ensure stable, non-blocking client communication.

### 2. The Authoritative Game Server (C++)
The master simulation layer. This is a headless, native Windows console application responsible for receiving player inputs, calculating game state (physics, collisions), and broadcasting the truth back to the clients.
* **Language:** C++ (compiled via MSVC)
* **Networking API:** Winsock2 (`ws2_32.lib`) / Raw UDP Sockets.
* **Technical Highlights:**
  * **Low-Latency UDP Protocol:** Bypasses TCP overhead, utilizing non-blocking `SOCK_DGRAM` sockets to process real-time game ticks natively on port 9000.
  * **Binary Serialization & Memory Alignment:** Transmits data using raw memory structs rather than heavy JSON strings. Enforces strict compiler memory padding (`#pragma pack(push, 1)`) to ensure byte-perfect alignment across different CPU architectures.
  * **Endianness Management:** Native handling of host-to-network byte order conversions (`htons`, `ntohs`) to ensure cross-platform routing stability.

### 3. The Thin Game Client (C++)
The visual and input layer. Operates strictly as a "dumb terminal" that parses local player intent, sends it to the server, and renders the authoritative state received from the network.
* **Language:** C++ 
* **Graphics & Hardware Abstraction:** SDL3 (Simple DirectMedia Layer)
* **Package Management:** `vcpkg`
* **Technical Highlights:**
  * **Hardware-Accelerated Rendering:** Bypasses complex graphics APIs (like DirectX/Vulkan) by leveraging SDL3's built-in 2D renderer to draw sub-pixel perfect floating-point geometry (`SDL_FRect`) natively via the GPU.
  * **Event Polling & Input Capture:** Utilizes native keyboard state polling (`SDL_GetKeyboardState`) translated directly into packed binary structs for network transmission.
  * **Decoupled Game Loop:** Separates the input, update, and render phases, allowing network packets to be parsed independently of monitor refresh rates.

## Core Engineering Principles Demonstrated
* **Engine Agnosticism:** Proves the ability to build and manipulate the underlying systems that power modern game engines (memory allocation, loop architecture, hardware abstraction).
* **Network Topology Mastery:** Demonstrates an understanding of why UDP is required for fast-paced action games and how to handle raw network streams at the OS level.
* **Monorepo CI/CD Readiness:** Organized logically for automated build pipelines, mirroring the enterprise development environments used by major AAA studios.
