.PHONY: default clean

default:
	cc -g *.c -o server
	./server

clean:
	rm -f ./server
	-fuser -k 8080/tcp

