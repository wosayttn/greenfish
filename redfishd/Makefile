# Compiler & flags
CC      := gcc
CFLAGS  := -g -Wall -O2 -I./mongoose -I./hooks -I.
LDFLAGS := -g
LDLIBS  := -ljansson -lpthread

# Target
TARGET := redfishd

# Source files
SRCS_MG      := ./mongoose/mongoose.c
SRCS_MAIN    := $(wildcard *.c)
SRCS_HOOKS   := $(wildcard ./hooks/*.c)

# Mongoose build options. See https://mongoose.ws/documentation/#build-options
CFLAGS_MG := -DMG_HTTP_DIRLIST_TIME_FMT="%Y/%m/%d %H:%M:%S"
CFLAGS_MG += -DMG_ENABLE_LINES=1 -DMG_ENABLE_IPV6=1 -DMG_ENABLE_SSI=1 -DMG_TLS=MG_TLS_BUILTIN
CFLAGS += $(CFLAGS_MG)

SRCS_EXTRA :=
SRCS := $(SRCS_MG) $(SRCS_MAIN) $(SRCS_HOOKS) $(SRCS_EXTRA)

OBJS := $(SRCS:.c=.o)
OBJS := $(OBJS:.S=.o)

CA_CERT := ca.crt
SRV_CERT := server.crt
SRV_KEY  := server.key

# Default target
all: cert $(TARGET)

# Link
$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) $(LDLIBS) -o $@

# Compile C -> object
%.o: %.c %.S
	$(CC) $(CFLAGS)  -c $< -o $@

# =============================
# TLS certificate generation
# =============================
cert: $(CA_CERT) $(SRV_CERT) $(SRV_KEY)

$(CA_CERT) $(SRV_CERT) $(SRV_KEY): generate.sh
	@echo ">>> Generating TLS certificate"
	@./generate.sh

# Clean
clean:
	rm -f $(OBJS) $(TARGET)

clean-all: clean
	rm -f $(CA_CERT) $(SRV_CERT) $(SRV_KEY)

# Phony targets
.PHONY: all clean clean-all cert
