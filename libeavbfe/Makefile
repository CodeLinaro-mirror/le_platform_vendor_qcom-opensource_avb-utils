.PHONY : clean

BUILD_DIR=.
OPT=-g
CFLAGS=$(OPT) -Wall -Wextra -Wno-parentheses
LDLIBS=
LDFLAGS=-L./

libeavbfe.so: qavblib.c
	$(CC) -o $(BUILD_DIR)/libeavbfe.so $(INCFLAGS) qavblib.c -fPIC -shared $(CFLAGS)

clean:
	$(RM) libeavbfe.so
