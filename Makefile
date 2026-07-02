#
# Makefile for lite-hash-db
#
# Builds:  lib/libhashdb.so  (shared library)
#
# Requirements: GCC
#

CC       = gcc
CFLAGS   = -Wall -Wextra -std=c99 -O2 -g -I.
SOFLAGS  = -shared -fPIC

SRCDIR   = src
LIBDIR   = lib
TARGET   = $(LIBDIR)/libhashdb.so
OBJS     = $(SRCDIR)/hash_db.o

.PHONY: all
all: $(TARGET)
	@echo ""
	@echo "Build complete: $(TARGET)"

# ── Release build (optimised for perf & size) ───────
.PHONY: release
release: clean
	@echo "Building release..."
	$(MAKE) all CFLAGS='-Wall -Wextra -std=c99 -O3 -DNDEBUG -flto -I.' SOFLAGS='-shared -fPIC -flto -s'

# ── Shared library ──────────────────────────────────
$(TARGET): $(OBJS) | $(LIBDIR)
	$(CC) $(SOFLAGS) -o $@ $^

$(LIBDIR):
	mkdir -p $(LIBDIR)

$(SRCDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

# ── Clean ───────────────────────────────────────────
.PHONY: clean
clean:
	-rm -f $(SRCDIR)/*.o
	-rm -rf $(LIBDIR)
