CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
LDFLAGS  += -pthread

all: chat_server chat_client

chat_server: src/server_main.cpp src/chat_server.cpp src/socket_utils.cpp src/chat_server.h src/socket_utils.h
	$(CXX) $(CXXFLAGS) -pthread src/server_main.cpp src/chat_server.cpp src/socket_utils.cpp -o $@ $(LDFLAGS)

chat_client: src/client_main.cpp src/socket_utils.cpp src/socket_utils.h
	$(CXX) $(CXXFLAGS) -pthread src/client_main.cpp src/socket_utils.cpp -o $@ $(LDFLAGS)

test: chat_server
	python3 tests/test_chat_server.py

clean:
	rm -f chat_server chat_client

.PHONY: all test clean
