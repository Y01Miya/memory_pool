queue_test: main.cpp ThreadSafeQueue.hpp MemoryPool.hpp
	g++ -std=c++17 -pthread -O2 -fsanitize=address -g main.cpp -o queue_test

clean:
	rm -f queue_test
