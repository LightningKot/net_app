CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread
LDFLAGS = -pthread

TARGETS = server client

all: $(TARGETS)

server: server.cpp package.h
	$(CXX) $(CXXFLAGS) -o server server.cpp $(LDFLAGS)

client: client.cpp package.h
	$(CXX) $(CXXFLAGS) -o client client.cpp $(LDFLAGS)

clean:
	rm -f $(TARGETS)

run-server:
	./server --port 9000 --max-connect 10

run-client:
	./client --ip 127.0.0.1 --port 9000

run-client-interactive:
	./client --ip 127.0.0.1 --port 9000

help:
	@echo "Commands:"
	@echo "  make               - Build server and client"
	@echo "  make clean         - Remove binaries"
	@echo "  make run-server    - Run server on port 9000"
	@echo "  make run-client    - Run client"
	@echo ""
	@echo "Server options:"
	@echo "  ./server --port <port> --max-connect <num> --time <sec> --dbg"
	@echo ""
	@echo "Client options:"
	@echo "  ./client --ip <ip> --port <port> --time <sec> --dbg"