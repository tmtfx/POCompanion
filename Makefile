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

ICON_RDEF := data/HaiPO.rdef
ICON_RSRC := $(OBJDIR)/POCompanion.rsrc

TARGET_DIR ?= bin

.PHONY: all clean run icon install

all: icon

# data/HaiPO.hvif and data/HaiPO.rdef are build-time-only (the icon they
# describe is already embedded in the binary's resources by the "icon"
# target) - only plural_forms.txt and the help pages are needed installed.
install: all
	mkdir -p $(TARGET_DIR)/POCompanion/data
	cp $(APP) $(TARGET_DIR)/POCompanion/
	cp data/plural_forms.txt $(TARGET_DIR)/POCompanion/data/
	cp -a data/help $(TARGET_DIR)/POCompanion/data/
	cp LICENSE $(TARGET_DIR)/POCompanion/

# Embeds the app icon as a resource in the binary itself (rather than a
# BFS attribute, which addattr-based icon-setting would use and which is
# lost if the binary is ever copied to a non-BFS filesystem) - runs after
# every link since the icon needs reapplying each time $(APP) is a fresh
# file.
icon: $(APP) $(ICON_RDEF)
	rc -o $(ICON_RSRC) $(ICON_RDEF)
	xres -o $(APP) $(ICON_RSRC)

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
