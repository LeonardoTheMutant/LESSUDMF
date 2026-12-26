CC := gcc
CPPFLAGS := -I.
CFLAGS   := -O2 -Wall -Wextra -std=c99
LDFLAGS  := -lm
LDLIBS   :=

SOURCES := lessudmf.c json.c config.c block.c map.c
OBJECTS := $(SOURCES:.c=.o)
DEPS    := $(OBJECTS:.o=.d)

TARGET := lessudmf

.PHONY: all debug clean run

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(SDL3_LIBS) $(LDLIBS)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="-O0 -g -Wall -Wextra" $(TARGET)

clean:
	$(RM) $(OBJECTS) $(DEPS) $(TARGET) a.out

-include $(DEPS)
