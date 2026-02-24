CC      = gcc
CFLAGS  = -O2 -Wall -Wextra

PREFIX  = /usr/local
BINDIR  = $(PREFIX)/bin

TARGET  = aorus-ctl

.PHONY: all install uninstall clean

all: $(TARGET)

$(TARGET): $(TARGET).c
	$(CC) $(CFLAGS) -o $@ $<

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

clean:
	rm -f $(TARGET)
