# spidereko advance - build with:  make        install for this user:  make install
#
# Pango is used (when its dev package is installed) to draw the web text and the text box of the settings
# window, because only Pango can shape Bengali and other complex scripts. Without it the plain Cairo text
# functions are used: everything works, but such scripts are drawn unshaped.
#   make NOPANGO=1     build without Pango even if it is installed
CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=gnu11 -Wall -Wextra -Wno-format-truncation $(shell pkg-config --cflags cairo x11 xext xrandr)
LDLIBS  += $(shell pkg-config --libs cairo x11 xext xrandr) -lm
OBJS     = main.o config.o sim.o paint.o web.o proc.o gui.o ui.o

ifndef NOPANGO
ifeq ($(shell pkg-config --exists pangocairo && echo yes),yes)
CFLAGS  += -DHAVE_PANGO $(shell pkg-config --cflags pangocairo)
LDLIBS  += $(shell pkg-config --libs pangocairo)
endif
endif

spidereko: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

%.o: %.c spidereko.h
	$(CC) $(CFLAGS) -c $< -o $@

install: spidereko
	./spidereko -install

uninstall: spidereko
	./spidereko -uninstall

clean:
	rm -f $(OBJS) spidereko

.PHONY: install uninstall clean
