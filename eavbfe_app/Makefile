.PHONY : clean

BUILD_DIR=.
OPT=-g
CFLAGS+=$(OPT) -Wall -Wextra -Wno-parentheses

CUR_PATH=$(shell pwd)
INC := "$(CUR_PATH)/../libeavbfe/inc"
SRC := $(wildcard *.c)
# linker flags
#LDFLAGS += $(BUILD_LDFLAGS)
LDFLAGS :=-L.

eavbfe_app: $(SRC)
	$(CC) $(LDFLAGS) $(LDLIBS) -o $@ $(CFLAGS) -I $(INC) -shared -fPIC $^

clean:
	$(RM) eavbfe_app
