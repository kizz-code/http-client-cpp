# ─────────────────────────────────────────────────────────────────────────────
# Makefile — Linux/Mac Build Instructions
#
# A Makefile tells the 'make' command HOW to compile your project.
# Run: make          → builds the project
# Run: make clean    → deletes build artifacts
# Run: make run      → builds and runs with example.com
# ─────────────────────────────────────────────────────────────────────────────

# CXX = the C++ compiler to use (g++ is the GNU C++ compiler)
CXX = g++

# CXXFLAGS = compiler options
#   -std=c++17     → use C++17 standard (for std::string_view and other features)
#   -Wall          → enable ALL common warnings (helps catch bugs)
#   -Wextra        → enable EXTRA warnings beyond -Wall
#   -g             → include debug symbols (so gdb can show line numbers)
CXXFLAGS = -std=c++17 -Wall -Wextra -g

# TARGET = the name of the output executable
TARGET = http_client

# SRCDIR = where our source files live
SRCDIR = src

# SOURCES = all .cpp files we want to compile
SOURCES = $(SRCDIR)/main.cpp $(SRCDIR)/http_client.cpp

# ── Default Target: build the executable ──────────────────────────────────
# The line below means: "to make TARGET, compile all SOURCES"
$(TARGET): $(SOURCES)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)
	@echo "✓ Build successful! Run with: ./$(TARGET) example.com"

# ── Clean: remove built files ─────────────────────────────────────────────
clean:
	rm -f $(TARGET)
	@echo "✓ Cleaned build artifacts"

# ── Run: build then run with example.com ─────────────────────────────────
run: $(TARGET)
	./$(TARGET) example.com

# ── Run against other sites ───────────────────────────────────────────────
demo: $(TARGET)
	./$(TARGET) neverssl.com

# Declare these as "phony" targets — they don't represent actual files
.PHONY: clean run demo
