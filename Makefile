CXXFLAGS = -std=c++17 -Wall -Wextra -pedantic -O2

all: orderbook tests

orderbook: main.cpp OrderBook.cpp MatchingEngine.cpp Order.h OrderBook.h MatchingEngine.h
	$(CXX) $(CXXFLAGS) -o $@ main.cpp OrderBook.cpp MatchingEngine.cpp

tests: tests.cpp OrderBook.cpp MatchingEngine.cpp Order.h OrderBook.h MatchingEngine.h
	$(CXX) $(CXXFLAGS) -o $@ tests.cpp OrderBook.cpp MatchingEngine.cpp

run: orderbook
	./orderbook

test: tests
	./tests

demo: orderbook
	./orderbook < demo_commands.txt

clean:
	rm -f orderbook tests

.PHONY: all run test demo clean
