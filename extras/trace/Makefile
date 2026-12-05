# Vergleich der Pin-Signale: Arduino-Treiber (src/) gegen ESPHome-Komponente
# (components/solum_epaper/) an einem nachgebildeten Panel. Laeuft auf dem Rechner.
#   make            bauen und mit 16 ms loop()-Takt vergleichen
#   make run GAP=1  mit 1 ms loop()-Takt
#   make dump       zusaetzlich alle Ereignisse ausgeben
REPO     := ../..
CXX      ?= c++
CXXFLAGS := -std=c++20 -O1 -Wall -Wno-unused-parameter -MMD -MP
BUILD    := build
GAP      ?= 16

ARDUINO_SRC := $(REPO)/src/Epd20.cpp $(REPO)/src/Epd29.cpp $(REPO)/src/Epd35.cpp
ESPHOME_SRC := $(wildcard $(REPO)/components/solum_epaper/*.cpp)

ARDUINO_OBJ := $(BUILD)/arduino_side.o $(patsubst $(REPO)/src/%.cpp,$(BUILD)/arduino_%.o,$(ARDUINO_SRC))
ESPHOME_OBJ := $(BUILD)/esphome_side.o $(patsubst $(REPO)/components/solum_epaper/%.cpp,$(BUILD)/esphome_%.o,$(ESPHOME_SRC))
COMMON_OBJ  := $(BUILD)/sim.o $(BUILD)/main.o

.PHONY: run dump clean
run: $(BUILD)/trace
	./$(BUILD)/trace $(GAP)
dump: $(BUILD)/trace
	./$(BUILD)/trace $(GAP) dump

$(BUILD)/trace: $(COMMON_OBJ) $(ARDUINO_OBJ) $(ESPHOME_OBJ)
	$(CXX) $^ -o $@

$(BUILD)/%.o: %.cpp sim.h common.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@
$(BUILD)/arduino_side.o: arduino_side.cpp sim.h common.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -Imock_arduino -I$(REPO)/src -c $< -o $@
$(BUILD)/arduino_%.o: $(REPO)/src/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -Imock_arduino -I$(REPO)/src -c $< -o $@
$(BUILD)/esphome_side.o: esphome_side.cpp sim.h common.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -Imock_esphome -I$(REPO)/components/solum_epaper -c $< -o $@
$(BUILD)/esphome_%.o: $(REPO)/components/solum_epaper/%.cpp $(wildcard $(REPO)/components/solum_epaper/*.h) | $(BUILD)
	$(CXX) $(CXXFLAGS) -Imock_esphome -I$(REPO)/components/solum_epaper -c $< -o $@

$(BUILD):
	mkdir -p $@
clean:
	rm -rf $(BUILD)

# Abhaengigkeiten von Headern (auch Mocks), vom Compiler erzeugt
-include $(wildcard $(BUILD)/*.d)
