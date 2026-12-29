#pragma once

struct Reading {
    int time, speed, charge, temperature;
};

// True when every field is inside the range this tool accepts.
bool is_valid(const Reading& reading);
