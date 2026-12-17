.PHONY: default build run clean

# By default, build and then start the server.
default: run

# -pthread is needed for the thread functions in main.c and client.c.
# -Wall -Wextra keep the compiler loud about mistakes.
build:
	cc -g -Wall -Wextra -pthread *.c -o server

# Run the freshly built server. It listens on port 8080 until killed.
run: build
	./server

clean:
	rm -f ./server
	-fuser -k 8080/tcp
