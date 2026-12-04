fix_spsc: main.cpp fix44_zero_copy.hpp spsc_queue.hpp
	g++ -std=c++17 -O2 -Wall -Wextra -Winterference-size -pthread main.cpp -o fix_spsc

fix_spsc_tsan: main.cpp fix44_zero_copy.hpp spsc_queue.hpp
	g++ -std=c++17 -O1 -g -fsanitize=thread -Winterference-size -pthread main.cpp -o fix_spsc_tsan
