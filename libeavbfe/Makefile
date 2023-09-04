.PHONY : clean

BUILD_DIR=.
OPT=-g
CFLAGS+=$(OPT) -Wall -Wextra -Wno-parentheses
CFLAGS+=-DUSE_GPTP


CUR_PATH=$(shell pwd)
INC := "$(CUR_PATH)/inc"
SRC := $(wildcard *.c)
# linker flags
#LDFLAGS += $(BUILD_LDFLAGS)
LDFLAGS :=-L.

libeavbfe.so: $(SRC)
	$(CC) $(LDFLAGS) $(LDLIBS) -o $@ $(CFLAGS) -I $(INC) -shared -fPIC $^

clean:
	$(RM) libeavbfe.so
