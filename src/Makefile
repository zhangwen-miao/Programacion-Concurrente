CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=gnu11
DEBUG_FLAGS = -Wall -Wextra -O2 -g -std=gnu11

all: secuencial

secuencial: secuencial.c common.c common.h
	$(CC) $(CFLAGS) secuencial.c common.c -o secuencial -lm

debug: secuencial.c common.c common.h
	$(CC) $(DEBUG_FLAGS) secuencial.c common.c -o secuencial -lm

clean:
	rm -f secuencial paralelo prodcons *.o callgrind.out*