.PHONY : clean

BUILD_DIR=.
OPT=-g
CFLAGS+=$(OPT) -Wall -Wextra -Wno-parentheses
LDLIBS=

# linker flags
#LDFLAGS += $(BUILD_LDFLAGS)

libeavbfe.so: qavblib.c
	$(CC) -o $(BUILD_DIR)/libeavbfe.so $(INCFLAGS) qavblib.c eavbdiag.c -fPIC -shared $(CFLAGS) $(LDFLAGS)

clean:
	$(RM) libeavbfe.so
