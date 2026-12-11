.PHONY: all clean run

all:
		cmake -S . -B build && cmake --build build

run:
		./build/p29_cli in.ppm out.ppm --gamma 0.6

clean:
		rm -rf build

test:
		./build/p29_tests