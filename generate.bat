@echo off 
echo:
echo Generating build files with Premake...
cd build
premake5.exe gmake
if %errorlevel% neq 0 (
    echo Failed to generate Makefile. Make sure premake5 is in your PATH.
    pause
    exit /b %errorlevel%
)
cd ..

echo:
echo Done! To build the project use `make` or `make config=release` commands. 
echo You can also use the `make run` command to run the executable automatically.