package main

import (
	"context"
	"fmt"
	"log"
	"net/http"
	"time"

	"github.com/coder/websocket"
	"github.com/coder/websocket/wsjson"
)

type Player struct {
	Name      string
	Conn      *websocket.Conn
	MatchChan chan MatchResponse
}

type MatchResponse struct {
	Status       string `json:"status"`
	ServerIP     string `json:"server_ip"`
	OpponentName string `json:"opponent_name"`
}

type Matchmaker struct {
	joinChan  chan *Player
	leaveChan chan *Player
}

func (m *Matchmaker) Run() {
	// Initialize a dynamic slice to hold our waiting line
	var queue []*Player

	log.Println("Pong Matchmaker Engine started...")

	for {
		select {
		// Event A: A player joins the queue
		case newPlayer := <-m.joinChan:
			// Add them to the back of the line
			queue = append(queue, newPlayer)
			log.Printf("%s entered the queue. Total in line: %d", newPlayer.Name, len(queue))

			// Check if we have enough players to form a 1v1 match
			if len(queue) >= 2 {
				// Pull the first two players from the front of the line
				player1 := queue[0]
				player2 := queue[1]

				// Chop those first two players off the front of the slice
				queue = queue[2:]

				log.Printf("MATCH STARTING: %s vs %s. Remaining in line: %d", player1.Name, player2.Name, len(queue))

				serverIP := "127.0.0.1:9000" // Hardcoded local C++ server IP for your setup

				// Alert both players' HTTP Goroutines asynchronously
				player1.MatchChan <- MatchResponse{Status: "MatchFound", ServerIP: serverIP, OpponentName: player2.Name}
				player2.MatchChan <- MatchResponse{Status: "MatchFound", ServerIP: serverIP, OpponentName: player1.Name}
			}

		// Event B: A player disconnects while waiting in line
		case leavingPlayer := <-m.leaveChan:
			// We must search the entire slice to find where this specific player was standing
			foundIndex := -1
			for i, p := range queue {
				if p == leavingPlayer {
					foundIndex = i
					break
				}
			}

			// If we found them, surgically remove them from the slice
			if foundIndex != -1 {
				// Shift all elements after foundIndex one position to the left
				copy(queue[foundIndex:], queue[foundIndex+1:])

				// Explicitly set the last element in the backing array to nil so the garbage collector can reclaim the memory.
				queue[len(queue)-1] = nil

				// Shrink the slice to reflect the new size
				queue = queue[:len(queue)-1]
				log.Printf("🧼 Surgically removed %s from the queue. Total remaining: %d", leavingPlayer.Name, len(queue))
			}
		}
	}
}

var mm = &Matchmaker{
	joinChan:  make(chan *Player),
	leaveChan: make(chan *Player),
}

func handleWebSocket(w http.ResponseWriter, r *http.Request) {
	c, err := websocket.Accept(w, r, &websocket.AcceptOptions{InsecureSkipVerify: true})
	if err != nil {
		return
	}
	defer c.CloseNow()

	ctx, cancel := context.WithCancel(r.Context())
	defer cancel()

	var incomingData struct {
		PlayerName string `json:"player_name"`
	}
	if err := wsjson.Read(ctx, c, &incomingData); err != nil {
		return
	}

	thisPlayer := &Player{
		Name:      incomingData.PlayerName,
		Conn:      c,
		MatchChan: make(chan MatchResponse),
	}

	// Submit to the engine
	mm.joinChan <- thisPlayer

	// Heartbeat Keep-Alive Loop
	go func() {
		ticker := time.NewTicker(10 * time.Second)
		defer ticker.Stop()
		for {
			select {
			case <-ctx.Done():
				return
			case <-ticker.C:
				pingCtx, pingCancel := context.WithTimeout(ctx, 5*time.Second)
				err := c.Ping(pingCtx)
				pingCancel()
				if err != nil {
					c.CloseNow()
					return
				}
			}
		}
	}()

	// WebSocket Writer Loop
	go func() {
		for response := range thisPlayer.MatchChan {
			wsjson.Write(ctx, c, response)
			if response.Status == "MatchFound" {
				return
			}
		}
	}()

	// Block here until network termination
	for {
		_, _, err := c.Read(ctx)
		if err != nil {
			log.Printf("Network disconnected for %s.", incomingData.PlayerName)
			break
		}
	}

	// Submit leave event to the Actor engine for slice cleanup
	mm.leaveChan <- thisPlayer
}

func main() {
	go mm.Run()

	mux := http.NewServeMux()
	mux.HandleFunc("GET /matchmake", handleWebSocket)

	fmt.Println("Pong Matchmaker running on port 8080.")
	http.ListenAndServe(":8080", mux)
}
