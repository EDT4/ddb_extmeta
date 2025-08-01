OUT?=ddb_extmeta.so

# TODO: Not sure if the -f* options help
CC?=gcc
CFLAGS+=-O3 -Wall -Wextra -Wpedantic -g -fPIC -fvisibility=hidden -ffunction-sections -fdata-sections -flto=auto -std=c99 -D_GNU_SOURCE
LDFLAGS+=-shared -flto

SRC_DIR?=src
OUT_DIR?=out

SOURCES?=$(wildcard $(SRC_DIR)/*.c)
OBJS?=$(patsubst $(SRC_DIR)/%.c, $(OUT_DIR)/%.o, $(SOURCES))

define compile
	$(CC) $(CFLAGS) $1 $2 $< -c -o $@
endef

define link
	$(CC) $(LDFLAGS) $1 $2 $3 -o $@
endef

all: out

run: out
	cp out/ddb_extmeta.so ~/.local/lib/deadbeef/
	deadbeef

out: mkdir_out $(SOURCES) $(OUT_DIR)/$(OUT)

mkdir_out:
	@echo "Creating build directory"
	@mkdir -p $(OUT_DIR)

$(OUT_DIR)/$(OUT): $(OBJS)
	@echo "Linking"
	@$(call link, $(OBJS))
	@strip -K ddb_extmeta_load $(OUT_DIR)/$(OUT)
	@echo "Stripping"
	@echo "Done!"

$(OUT_DIR)/%.o: $(SRC_DIR)/%.c
	@echo "Compiling $(subst $(OUT_DIR)/,,$@)"
	@$(call compile)

$(OUT_DIR)/db.o: $(OUT_DIR)/structure.sql

$(OUT_DIR)/structure.sql: $(SRC_DIR)/structure.sql
	@echo "Stringifying sql file."
	@python3 stringify.py $(SRC_DIR)/structure.sql $(OUT_DIR)/structure.sql

clean:
	@echo "Cleaning files from previous build..."
	@rm -r -f $(OUT_DIR)
