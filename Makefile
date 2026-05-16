CC      = clang
CFLAGS  = -Wall -Wextra -O2 -std=c11
TARGET  = kosu
SRCDIR  = src
SRCS    = $(SRCDIR)/main.c \
          $(SRCDIR)/util.c \
          $(SRCDIR)/collect.c \
          $(SRCDIR)/log.c \
          $(SRCDIR)/monitor.c \
          $(SRCDIR)/report.c
OBJS    = $(SRCS:.c=.o)

PREFIX  ?= /usr/local
BINDIR  = $(PREFIX)/bin

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(SRCDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

install: $(TARGET)
	install -d $(BINDIR)
	install -m 755 $(TARGET) $(BINDIR)/$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)
