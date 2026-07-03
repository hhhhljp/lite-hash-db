#
# Makefile for lite-hash-db
#
# Builds:  lib/libhashdb.so  (shared library)
#          lib/libhashdb.a   (static library)
#
# Requirements: GCC
#

CC       = gcc
AR       = ar
CFLAGS   = -Wall -Wextra -std=c99 -O2 -g -I.
SOFLAGS  = -shared -fPIC

SRCDIR   = src
LIBDIR   = lib
TARGET_SO = $(LIBDIR)/libhashdb.so
TARGET_A  = $(LIBDIR)/libhashdb.a
OBJS     = $(SRCDIR)/hash_db.o

.PHONY: all
all: $(TARGET_SO) $(TARGET_A)
	@echo ""
	@echo "Build complete: $(TARGET_SO)"
	@echo "                $(TARGET_A)"

.PHONY: release
release: clean
	@echo "Building release..."
	$(MAKE) all CFLAGS='-Wall -Wextra -std=c99 -O3 -DNDEBUG -flto -I.' SOFLAGS='-shared -fPIC -flto -s'

$(TARGET_SO): $(OBJS) | $(LIBDIR)
	$(CC) $(SOFLAGS) -o $@ $^

$(TARGET_A): $(OBJS) | $(LIBDIR)
	$(AR) rcs $@ $^

$(LIBDIR):
	mkdir -p $(LIBDIR)

$(SRCDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

.PHONY: clean
clean:
	-rm -f $(SRCDIR)/*.o
	-rm -rf $(LIBDIR)
