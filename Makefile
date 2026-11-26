# Makefile for the IFJ26 project
# Author: Antonín Hrnčíř [xhrncia00]

# Compiler and flags
CC = gcc
CFLAGS = -std=c11 -g -Werror -Wextra -Wall

# Flags for pdflatex
LTXFLAGS = -interaction=batchmode -halt-on-error -output-directory=$(OBJ_DIR)

# Directories
SRC_DIR = src
OBJ_DIR = obj
TEST_DIR = tests
UTEST_DIR = $(TEST_DIR)/unit_tests
DOC_DIR = doc
DOC_MAIN = dokumentace.tex
DOC_SRCS = $(wildcard $(DOC_DIR)/*.tex)
FORMAT_BACKUP_DIR = .pre-format

# Setting latex directories
export TEXINPUTS = $(DOC_DIR)//:
export BIBINPUTS = $(DOC_DIR)//:

# Files
HEADERS = $(wildcard $(SRC_DIR)/*.h)
SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))

# Target binary program
TARGET_BIN = ifj26_compiler

.PHONY: build all clean test utest format doc

build: $(TARGET_BIN)

#		   TODO  TODO        TODO
all: build utest test format doc

# Check if clang-format is available, backup the sources and format them
# Backup in case the formatter messes something up
# AI Disclaimer: Google Gemini Plus has been used to help me check if clang-format is installed
# 	Prompt: "How do I check if clang-format is available using Makefile and based on that I continue or not?"
format: $(SRCS) $(HEADERS) | $(FORMAT_BACKUP_DIR)
	@command -v clang-format >/dev/null 2>&1 || { \
		echo "Error: clang-format is not installed."; \
		exit 1; \
	}
	printf "Current source code backup will be saved to %s\n" $(FORMAT_BACKUP_DIR)
	@rm -f $(FORMAT_BACKUP_DIR)/*.c $(FORMAT_BACKUP_DIR)/*.h
	@cp $(SRC_DIR)/*.c $(FORMAT_BACKUP_DIR)
	@cp $(SRC_DIR)/*.h $(FORMAT_BACKUP_DIR)
	clang-format -i -style=file $(SRC_DIR)/*.c $(SRC_DIR)/*.h

# Running pdflatex on documentation
doc: $(DOC_SRCS) | $(OBJ_DIR)
	pdflatex $(LTXFLAGS) $(DOC_MAIN) >/dev/null || (cat $(OBJ_DIR)/dokumentace.log && exit 1)
	biber $(OBJ_DIR)/dokumentace >/dev/null || (cat $(OBJ_DIR)/dokumentace.blg && exit 1)
	pdflatex $(LTXFLAGS) $(DOC_MAIN) $< >/dev/null || (cat $(OBJ_DIR)/dokumentace.log && exit 1)
	pdflatex $(LTXFLAGS) $(DOC_MAIN) $< >/dev/null || (cat $(OBJ_DIR)/dokumentace.log && exit 1)
	mv $(OBJ_DIR)/dokumentace.pdf .

# Target binary rules
$(TARGET_BIN): $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(OBJ_DIR):
	mkdir -p $@

$(FORMAT_BACKUP_DIR):
	mkdir -p $@

#TODO
clean:
	rm -rf $(OBJ_DIR) $(FORMAT_BACKUP_DIR) $(TARGET_BIN)

# Include generated dependencies
-include $(OBJ_DIR)/*.d
