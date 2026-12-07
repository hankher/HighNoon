UNAME_S := $(shell uname -s)
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += -Iinclude

ifeq ($(UNAME_S),Darwin)
CXX := clang++
PKG_CONFIG ?= pkg-config
ALLEGRO_PACKAGES := allegro_main-5 allegro_image-5 allegro_ttf-5 allegro_font-5 \
                    allegro_primitives-5 allegro_acodec-5 allegro_audio-5 \
                    allegro_memfile-5 allegro-5
MAC_PACKAGES := $(ALLEGRO_PACKAGES) bullet assimp glew
# Prefer Homebrew's platform headers. The vendored GLM headers are a fallback.
CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(MAC_PACKAGES)) \
            -idirafter third_party/include -DGL_SILENCE_DEPRECATION
LDLIBS += $(shell $(PKG_CONFIG) --libs $(MAC_PACKAGES)) -framework OpenGL
PHYSICS_LIBS = $(shell $(PKG_CONFIG) --libs bullet)
BUILD_DIR := build/macos-$(shell uname -m)
MAC_OBJECT := $(BUILD_DIR)/WindowMetricsMac.o
LDLIBS += -framework Cocoa
GAME := HighNoon
PLATFORM_DEPS := check-mac-deps

.PHONY: check-mac-deps
check-mac-deps:
	@$(PKG_CONFIG) --exists $(MAC_PACKAGES) || { echo 'Run bash setup-mac.sh first.' >&2; exit 1; }
else ifeq ($(OS),Windows_NT)
CXX := g++
CPPFLAGS += -isystem third_party/include -isystem third_party/include/bullet
ALLEGRO_LIBS := -lallegro_main -lallegro_image -lallegro_ttf -lallegro_font -lallegro_primitives -lallegro_acodec -lallegro_audio -lallegro_memfile -lallegro
PHYSICS_LIBS := -Lthird_party/lib -lBulletDynamics -lBulletCollision -lLinearMath
LDLIBS += -Lthird_party/lib -lassimp -lglew32 $(PHYSICS_LIBS) $(ALLEGRO_LIBS) -lopengl32
BUILD_DIR := build
EXE_SUFFIX := .exe
GAME := HighNoon.exe
# The Windows tests live in build/, while their vendored DLLs live in the root.
TEST_ENV = PATH="$(CURDIR):$$PATH"
else
$(error High Noon supports Windows MSYS2 UCRT64 and macOS)
endif

CORE := Duel.cpp OpponentAI.cpp Bonus.cpp CharacterAnimation.cpp CombatParticles.cpp ScoreRecord.cpp
SOURCES := $(addprefix src/,$(CORE)) $(filter-out $(addprefix src/,$(CORE)),$(wildcard src/*.cpp src/*/*.cpp))
OBJECTS := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(SOURCES)) $(MAC_OBJECT)
CORE_OBJECTS := $(addprefix $(BUILD_DIR)/,$(CORE:.cpp=.o))
GAME_TEST := $(BUILD_DIR)/game-tests$(EXE_SUFFIX)
PHYSICS_TEST := $(BUILD_DIR)/physics-tests$(EXE_SUFFIX)
TESTS := $(GAME_TEST) $(PHYSICS_TEST)

.DEFAULT_GOAL := release
.PHONY: release run test clean

release: $(GAME)

$(GAME): $(OBJECTS) Makefile | $(PLATFORM_DEPS)
	$(CXX) $(LDFLAGS) $(OBJECTS) -o "$@" $(LDLIBS)

$(BUILD_DIR)/%.o: src/%.cpp Makefile | $(PLATFORM_DEPS)
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

$(BUILD_DIR)/%.o: src/%.mm Makefile | $(PLATFORM_DEPS)
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fblocks -MMD -MP -c "$<" -o "$@"

$(GAME_TEST): tests/test.cpp $(CORE_OBJECTS) Makefile $(wildcard include/*.h) | $(PLATFORM_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test.cpp $(CORE_OBJECTS) -o "$@"

$(PHYSICS_TEST): tests/test_physical_animation.cpp $(BUILD_DIR)/physics/PhysicalAnimation.o Makefile $(wildcard include/physics/*.h) | $(PLATFORM_DEPS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_physical_animation.cpp $(BUILD_DIR)/physics/PhysicalAnimation.o -o "$@" $(PHYSICS_LIBS)

run: release
	./$(GAME)

test: $(TESTS)
	$(TEST_ENV) ./$(GAME_TEST)
	$(TEST_ENV) ./$(PHYSICS_TEST)

clean:
	$(RM) -- $(GAME) $(TESTS) $(OBJECTS) $(OBJECTS:.o=.d)

-include $(OBJECTS:.o=.d)
