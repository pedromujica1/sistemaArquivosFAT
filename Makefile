CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -O2 -I.
LDFLAGS = -lm

TARGET  = fs16
SRCS    = main.c disk.c fat.c dir.c
OBJS    = $(SRCS:.c=.o)
HDR     = fs.h

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET) *.img

run: all
	./$(TARGET)