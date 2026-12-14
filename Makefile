# Path to the workspace folder (where the Makefile is located)
workspaceFolder = .
# Compile and link with FFTW (Fastest Fourier Transform in the West): true / false
# Can also be set from the command line, e.g: make ENABLE_FFTW=true
ENABLE_FFTW ?= false

# Detect OS
ifeq ($(OS),Windows_NT) # Windows
    CPPFLAGS = g++ --std=c++17 -fdiagnostics-color=always -Wall -g -I${workspaceFolder}/include -I${workspaceFolder}/src
    CFLAGS = gcc -std=c11 -Wall -g -I${workspaceFolder}/include -I${workspaceFolder}/src
    CLIBS = -L${workspaceFolder}/lib/windows
    LDFLAGS = -lglfw3dll -lopengl32
    FFTW_LDFLAGS = -lfftw3-3 -lfftw3f-3 -lm
    all: copy_lib_w copy_res_w build
else
    UNAME_S := $(shell uname -s)
    ifeq ($(UNAME_S), Darwin) # macOS
        CPPFLAGS = clang++ -std=c++17 -fcolor-diagnostics -fansi-escape-codes -Wall -g -I${workspaceFolder}/include -I${workspaceFolder}/src
        CFLAGS = clang -std=c11 -Wall -g -I${workspaceFolder}/include -I${workspaceFolder}/src
        CLIBS = -L${workspaceFolder}/lib/macOS ${workspaceFolder}/bin/libglfw.3.dylib
        LDFLAGS = -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo -framework CoreFoundation -Wno-deprecated -Wl,-rpath,.
        # Homebrew installs to /opt/homebrew on Apple Silicon, which the linker doesn't search by default
        # (falls back to /opt/homebrew when "brew" isn't on the PATH, e.g. when make is launched from an IDE)
        BREW_PREFIX = $(or $(shell brew --prefix 2>/dev/null),$(wildcard /opt/homebrew))
        FFTW_LDFLAGS = $(addprefix -L,$(addsuffix /lib,$(BREW_PREFIX))) -lfftw3 -lfftw3f -lm
        all: copy_lib_m copy_res_m build
    else ifeq ($(UNAME_S), Linux) # Linux
        CPPFLAGS = g++ --std=c++17 -fdiagnostics-color=always -Wall -g -I${workspaceFolder}/include -I${workspaceFolder}/src
        CFLAGS = gcc -std=c11 -Wall -g -I${workspaceFolder}/include -I${workspaceFolder}/src
        CLIBS = -L${workspaceFolder}/lib/linux
        LDFLAGS = -lglfw -lGL -lX11 -lpthread -lXrandr -lXi -ldl
        FFTW_LDFLAGS = -lfftw3 -lfftw3f -lm
        all: copy_lib_l copy_res_l build
    else
        $(error Unsupported OS: $(UNAME_S))
    endif
endif

# Add FFTW to the link only when enabled ("strip" ignores spaces around the value)
ifeq ($(strip $(ENABLE_FFTW)),true)
    LDFLAGS += $(FFTW_LDFLAGS)
endif

# Source and object files
SRC_FILES = $(wildcard ${workspaceFolder}/src/*.cpp)
OBJ_FILES = $(patsubst ${workspaceFolder}/src/%.cpp, ${workspaceFolder}/bin/%.o, $(SRC_FILES)) ${workspaceFolder}/bin/glad.o

# Rule to compile .o files from .cpp files (-MMD -MP also writes a .d file listing the headers each .o depends on)
${workspaceFolder}/bin/%.o: ${workspaceFolder}/src/%.cpp | $(workspaceFolder)/bin
	$(CPPFLAGS) -MMD -MP -c $< -o $@

# Rule to compile glad.o
${workspaceFolder}/bin/glad.o: ${workspaceFolder}/src/glad.c | $(workspaceFolder)/bin
	$(CFLAGS) -MMD -MP -c $< -o $@

build: $(OBJ_FILES) | $(workspaceFolder)/bin
	$(CPPFLAGS) $(CLIBS) $(OBJ_FILES) -o ${workspaceFolder}/bin/main $(LDFLAGS)

# Rebuild objects when a header they include changes
-include $(OBJ_FILES:.o=.d)

# Copy library and resources (MacOS)
copy_lib_m:
	@echo "Copying library for MacOS..."
	cp -rf ${workspaceFolder}/lib/macOS/libglfw.3.dylib ${workspaceFolder}/bin/libglfw.3.dylib

copy_res_m:
	@echo "Copying resources for MacOS..."
	mkdir -p ${workspaceFolder}/bin/res && cp -rf ${workspaceFolder}/src/res/* ${workspaceFolder}/bin/res

# Copy library and resources (Windows)
# Note: keep the blank line after each xcopy line that ends with a backslash,
# otherwise make joins it with the line that follows
copy_lib_w:
	@echo "Copying library for Windows..."
	cmd /c xcopy /D /I ${workspaceFolder}\lib\windows\glfw3.dll ${workspaceFolder}\bin\

ifeq ($(strip $(ENABLE_FFTW)),true)
	cmd /c xcopy /D /I ${workspaceFolder}\lib\windows\libfftw3-3.dll ${workspaceFolder}\bin\

	cmd /c xcopy /D /I ${workspaceFolder}\lib\windows\libfftw3f-3.dll ${workspaceFolder}\bin\

endif

copy_res_w:
	@echo "Copying resources for Windows..."
	cmd /c xcopy /E /I /Y ${workspaceFolder}\src\res ${workspaceFolder}\bin\res

# Copy library and resources (Linux)
copy_lib_l:
	@echo "Copying library for Linux... [Skipped!]"
	# cp -rf ${workspaceFolder}/lib/linux/* ${workspaceFolder}/bin/

copy_res_l:
	@echo "Copying resources for Linux..."
	mkdir -p ${workspaceFolder}/bin/res && cp -rf ${workspaceFolder}/src/res/* ${workspaceFolder}/bin/res

# Remove build outputs (objects, dependency files and the executable)
# On Windows the file list is expanded by make (no quotes or wildcards in the command),
# so it works the same whether make uses cmd or sh as its shell
CLEAN_FILES_W = $(wildcard ${workspaceFolder}/bin/*.o ${workspaceFolder}/bin/*.d ${workspaceFolder}/bin/main.exe)
clean:
ifeq ($(OS),Windows_NT)
	-$(if $(CLEAN_FILES_W),cmd /c del /Q $(subst /,\,$(CLEAN_FILES_W)))
else
	rm -f ${workspaceFolder}/bin/*.o ${workspaceFolder}/bin/*.d ${workspaceFolder}/bin/main
endif

# Parallel build (add -jN option to run with N jobs)
.PHONY: all build clean copy_lib_m copy_lib_w copy_lib_l copy_res_m copy_res_w copy_res_l

# FFT bonus (fft_bonus/): a separate program, "bin/fft", that reuses the ray tracer without OpenGL.
# Needs FFTW (see "Enabling FFTW" in ENGINE_README.md). Run it from inside "bin": ./fft ../fft_bonus/scenes/checker_facing.txt
FFT_SRC = $(wildcard ${workspaceFolder}/fft_bonus/*.cpp) \
          ${workspaceFolder}/src/Scene.cpp ${workspaceFolder}/src/Objects.cpp ${workspaceFolder}/src/Lights.cpp \
          ${workspaceFolder}/src/RayTracer.cpp ${workspaceFolder}/src/stb_image_write.cpp

fft: $(FFT_SRC) $(wildcard ${workspaceFolder}/fft_bonus/*.h) | $(workspaceFolder)/bin
	$(CPPFLAGS) -O2 $(FFT_SRC) -o ${workspaceFolder}/bin/fft $(FFTW_LDFLAGS)

.PHONY: fft
