.PHONY : clean

BUILD_DIR=.
OPT=-g
CFLAGS+=$(OPT) -Wall -Wextra -Wno-implicit-function-declaration -fvisibility=default -I.

CUR_PATH=$(shell pwd)
SRC := $(wildcard *.c)
# linker flags
#LDFLAGS += $(BUILD_LDFLAGS)
CFLAGS+= -I${CUR_PATH}/../libeavbfe/inc/
LDFLAGS +=-L. -L${CUR_PATH}/../libeavbfe/
LDLIBS += -leavbfe -lglib-2.0

eavbfe_test: $(SRC)
	$(CC) -fPIC $^ $(LDFLAGS) $(LDLIBS) $(CFLAGS) -o $@

clean:
	$(RM) eavbfe_test
