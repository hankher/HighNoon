CXX := g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += -Iinclude -isystem third_party/include -isystem third_party/include/bullet
ALLEGRO_LIBS := -lallegro_main -lallegro_image -lallegro_ttf -lallegro_font -lallegro_primitives -lallegro_acodec -lallegro_audio -lallegro_memfile -lallegro
PHYSICS_LIBS := -lBulletDynamics -lBulletCollision -lLinearMath
LDLIBS := -Lthird_party/lib -lassimp -lglew32 $(PHYSICS_LIBS) $(ALLEGRO_LIBS) -lopengl32

CORE := Duel.cpp OpponentAI.cpp Bonus.cpp CharacterAnimation.cpp CombatParticles.cpp ScoreRecord.cpp
SOURCES := $(addprefix src/,$(CORE)) $(filter-out $(addprefix src/,$(CORE)),$(wildcard src/*.cpp src/*/*.cpp))
OBJECTS := $(patsubst src/%.cpp,build/%.o,$(SOURCES))
CORE_OBJECTS := $(addprefix build/,$(CORE:.cpp=.o))
GAME := HighNoon.exe
TESTS := build/game-tests.exe build/physics-tests.exe

.DEFAULT_GOAL := release
.PHONY: release run test clean

release: $(GAME)

$(GAME): $(OBJECTS) Makefile
	$(CXX) $(LDFLAGS) $(OBJECTS) -o "$@" $(LDLIBS)

build/%.o: src/%.cpp Makefile
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c "$<" -o "$@"

build/game-tests.exe: tests/test.cpp $(CORE_OBJECTS) Makefile $(wildcard include/*.h)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test.cpp $(CORE_OBJECTS) -o "$@"

build/physics-tests.exe: tests/test_physical_animation.cpp build/physics/PhysicalAnimation.o Makefile $(wildcard include/physics/*.h)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_physical_animation.cpp build/physics/PhysicalAnimation.o -o "$@" -Lthird_party/lib $(PHYSICS_LIBS)

run: release
	./$(GAME)

test: $(TESTS)
	PATH="$(CURDIR):$$PATH" ./build/game-tests.exe
	PATH="$(CURDIR):$$PATH" ./build/physics-tests.exe

clean:
	$(RM) -- $(GAME) $(TESTS) $(OBJECTS) $(OBJECTS:.o=.d)

-include $(OBJECTS:.o=.d)
