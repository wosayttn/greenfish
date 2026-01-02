#FLAGS=$(shell /usr/bin/pkg-config --libs --cflags libnl-3.0 libnl-genl-3.0)

# Cross compiling against a local copy of libnl
CC = gcc
CFLAGS=-I./mongoose -I. -I./hooks -Wall -O2
LDFLAGS =
LIBS= -ljansson

SRCS = \
    *.c \
    ./hooks/*.c \
    ./mongoose/mongoose.c

TARGET = redfishd
all:
	$(CC) $(SRCS) $(CFLAGS) $(LDFLAGS) $(LIBS) -o $(TARGET)

clean:
	rm $(TARGET)
