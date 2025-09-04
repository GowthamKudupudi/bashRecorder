#!/bin/bash

g++ -g -O0 -std=c++23 -static bashRecorder.cpp -I/mnt/Ganges/workspace/FFJSON -I/mnt/Ganges/workspace/logger  -I/mnt/Ganges/workspace  -I/mnt/Ganges/workspace/FFJSON/build/Linux/x86_64/debug  -L/mnt/Ganges/workspace/FFJSON/build/Linux/x86_64/debug -L/mnt/Ganges/workspace/ferrybase/build/Linux/x86_64/debug -L/mnt/Ganges/workspace/logger/build/Linux/x86_64/debug -lFFJSON -lferrybase -llogger -ljpeg -Wno-changes-meaning -o bashRecorder
