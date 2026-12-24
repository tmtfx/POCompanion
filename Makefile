APP := bin/POCompanion

HAIKU_HEADERS := /boot/system/develop/headers
INCLUDES := \
	-I$(HAIKU_HEADERS)/os \
	-I$(HAIKU_HEADERS)/os/app \
	-I$(HAIKU_HEADERS)/os/interface \
	-I$(HAIKU_HEADERS)/os/kernel \
	-I$(HAIKU_HEADERS)/os/storage \
	-I$(HAIKU_HEADERS)/os/support \
	-I$(HAIKU_HEADERS)/os/locale \
	-I$(HAIKU_HEADERS)/os/translation \
	-I$(HAIKU_HEADERS)/enchant-2 \
	-I$(HAIKU_HEADERS)

CXX := g++
CXXFLAGS := -std=c++17 -Wall -O0 -g $(INCLUDES)
LDFLAGS := -lbe -ltracker -ltranslation -lenchant-2 -lsqlite3 -lstdc++

SRCDIR := src
OBJDIR := objects

SOURCES := $(wildcard $(SRCDIR)/*.cpp)
OBJECTS := $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(SOURCES))

.PHONY: all clean run

all: $(APP)

$(APP): $(OBJECTS) | bin
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

bin:
	mkdir -p bin

run: all
	./$(APP)

clean:
	rm -rf $(OBJDIR) $(APP)
