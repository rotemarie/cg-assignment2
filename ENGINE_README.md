# Basic OpenGL


## How to install "make" command and C/C++ compilers:


### For Windows (make):


#### Option 1 (Install with `Chocolatey`):

1. Install `Chocolatey` from following website: \
   https://chocolatey.org/install

2. After finishing the installation intall `make` using the following command on the CMD (Run as adimistrator):
   ```
   choco install make
   ```


#### Option 2 (Install with `MSYS2`):

1. Install `MSYS2` from the following website: \
   https://www.msys2.org/

2. Open `MSYS2` and intall `make` using the following command (on the opened console):
   ```
   pacman -S make
   ```


### For Windows (C/C++ compilers):

1. Go to the following website: \
   https://code.visualstudio.com/docs/cpp/config-mingw

2. Follow the guide on how to install the C/C++ compilers and validate that they are installed by using the following commands on the CMD:
   ```
   gcc --version
   g++ --version
   ```


### For Windows (Enabling FFTW - Fastest Fourier Transform in the West):

FFTW for Windows is already included under the folder `lib/windows` (the `libfftw3` files), so there is nothing to install. \
FFTW is disabled by default, see [How to compile with FFTW](#how-to-compile-with-fftw) to enable it.

**Note:** In case that `make` fails to link with the `libfftw3` files, use one of the following options:

#### Option 1 (Link directly with the `.dll` files):

1. Delete the files with the `.lib` extension that contain the name: `libfftw3`. \
   The MinGW linker (`g++`) can link directly with the `.dll` files in the same folder.

#### Option 2 (Create the import libraries with `dlltool`):

1. Navigate with the CMD to the path `lib/windows` and run the following commands (`dlltool` is installed with the MinGW compilers):
   ```
   dlltool -d libfftw3-3.def -D libfftw3-3.dll -l libfftw3-3.dll.a
   dlltool -d libfftw3f-3.def -D libfftw3f-3.dll -l libfftw3f-3.dll.a
   ```

#### Option 3 (Create the import libraries with `Visual Studio`):

1. Delete the files with the `.lib` extension that contain the name: `libfftw3`.

2. Make sure that the command `lib` in the CMD is working. \
   If not, add to your computer Environment Variables, under `System variables > Path`, the following path: \
   Option 1:
   ```
   C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64
   ```
   Option 2:
   ```
   C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64
   ```
   **Note:**
   - The path may differ a bit based on the installed Visual Studio Version.
   - See the following link for help: \
   https://stackoverflow.com/questions/5343932/lib-exe-visual-studio-generating-lib-files-from-dlls-and-def-files

3. Navigate with the CMD to the path `lib/windows` and run the following commands on the CMD:
   ```
   lib /def:libfftw3-3.def
   lib /def:libfftw3f-3.def
   ```
   **Note:**
   - In some cases the machine type needs to be set explicitly, for example: `lib /machine:x64 /def:libfftw3-3.def`
   - These commands also create files with the `.exp` extension, which are not needed and can be deleted.
   - See the FFTW guide for Windows for more details: \
   https://www.fftw.org/install/windows.html


### For MacOS (make `+` C/C++ compilers):

1. Install `Xcode Command Line Tools` using the following command on the Terminal:
   ```
   xcode-select --install
   ```

2. (Optional) Install `brew` from the following website: \
   https://brew.sh/

3. (Optional) Install with `brew` the `GLFW` library using the following command on the Terminal:
   ```
   brew install glfw
   ```


### For MacOS (Enabling FFTW - Fastest Fourier Transform in the West):

1. Install `brew` from the following website: \
   https://brew.sh/

2. Install `fftw` using the following command on the Terminal:
   ```
   brew install fftw
   ```

3. Enable FFTW when compiling, see [How to compile with FFTW](#how-to-compile-with-fftw). \
   The Makefile finds the `brew` libraries automatically (including `/opt/homebrew` on Apple Silicon).


## For Linux (make `+` C/C++ compilers):

1. (Optional) Update the Linux OS using the following command on the Terminal:
   ```
   sudo apt update
   ```

2. Install `g++` using the following command on the Terminal:
   ```
   sudo apt install build-essential g++
   ```

3. Install `OpenGL` and `GLFW` using the following command on the Terminal:
   ```
   sudo apt install libgl-dev libglfw3-dev libxi-dev
   ```


### For Linux (Enabling FFTW - Fastest Fourier Transform in the West):

1. Install `fftw` using the following command on the Terminal:
   ```
   sudo apt install libfftw3-dev
   sudo apt install libfftw3-single3
   ```

2. Enable FFTW when compiling, see [How to compile with FFTW](#how-to-compile-with-fftw).


## How to compile and run the OpenGL Engine using the Makefile:


### Using the CMD/Terminal:

1. Open the CMD/Terminal.

2. Navigate to the project folder using `cd` commands.

3. Run the following command:
   ```
   make
   ```

4. Run the following commands:
   ```
   cd bin
   ./main
   ```

   **Note:** Run the program from inside the `bin` folder, since the shaders and textures are loaded from `res` relative to it.

5. (Optional) To delete the compiled files and build again from scratch, run the following command:
   ```
   make clean
   ```


### How to compile with FFTW:

FFTW is disabled by default. To enable it, do one of the following:

- Change the following line at the top of the [Makefile](Makefile) from `false` to `true`:
  ```
  ENABLE_FFTW ?= false
  ```

- Or keep the Makefile as is, and enable it only for a single build:
  ```
  make ENABLE_FFTW=true
  ```

Examples that use FFTW are available under `examples/fftw` (double precision) and `examples/fftwf` (single precision).


### Using Visual Studio Code:

1. Download Visual Studio Code from: \
   https://code.visualstudio.com/download

2. Download the `C/C++ Extension Pack` from the Visual Studio Code Extensions or from: \
   https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools-extension-pack

3. Download the `Makefile Tools Extension` from the Visual Studio Code Extensions or from: \
   https://marketplace.visualstudio.com/items?itemName=ms-vscode.makefile-tools

4. Configure the `Makefile Tools Extension` to compile the engine: using the available [Makefile](Makefile):

   1. Edit the `Makefile` option, and set `The path to the makefile of the project` as: `Makefile`.

   2. Click on the `...` button near the `Play` button, and then choose: `Makefile:Configure`.

   3. Edit the `Lunch target` option, and choose the first option: `main()`.

   4. Click on the `Play` button and validate that the program compiles and runs successfully.

`Notice:` With this tool you can run the OpenGL in Debugging mode as well.


## MacOS known issue with "libglfw.3.dylib" file:

The MacOS tends to block the file: "libglfw.3.dylib" which is crucial for running the OpenGL Engine. 
To remove the block, open the MacOS "Settings", go to "Privacy & Security", scroll down until you find the "libglfw.3.dylib" and choose to enable permission for it.


## Windows known issue with "Conda" (Anaconda / Miniconda):

Make sure that `Conda` is not active in the CMD/Terminal when running the OpenGL Engine (the prompt should not start with `(base)` or with another environment name). \
An active `Conda` environment places its own older copies of the C++ runtime files (such as `libstdc++-6.dll`) before the ones of the MinGW compilers, which can cause the program to exit immediately without showing any window or error message.

To deactivate `Conda`, run the following command on the CMD/Terminal until the environment name disappears from the prompt:
```
conda deactivate
```


## Useful guides for building the OpenGL Engine:

- For Windows: \
  https://www.youtube.com/watch?v=hRInLNR9iRg

- For MacOS: \
  https://www.youtube.com/watch?v=7-dL6a5_B3I

- For Linux: \
  https://www.youtube.com/watch?v=JxDLGHil-Cw


## Useful YouTube guides:

- The Cherno: \
  https://www.youtube.com/watch?v=W3gAzLwfIP0&list=PLlrATfBNZ98foTJPJ_Ev03o2oq3-GGOS2

- Victor Gordan: \
  https://www.youtube.com/watch?v=XpBGwZNyUh0&list=PLPaoO-vpZnumdcb4tZc4x5Q-v7CkrQ6M-


## Library sources:

- GLFW: \
  https://www.glfw.org/

- GLAD: \
  https://glad.dav1d.de/

- GLEW (Not used, But works similar to GLAD): \
  https://glew.sourceforge.net/

- stb: \
  https://github.com/nothings/stb

- glm: \
  https://github.com/g-truc/glm/releases/tag/1.0.1

- fftw: \
  https://www.fftw.org/download.html \
  **Note:** FFTW is licensed under the GNU GPL (v2 or later), so a program that is distributed linked with FFTW must follow the GPL terms.
