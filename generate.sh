#!/bin/bash

echo ""
echo "Generating build files with Premake..."
cd build
premake5 gmake
cd ..

echo ""
echo "Done! To build the project use `make` or `make config=release` commands."
echo "You can also use the `make run` command to run the executable automatically."

