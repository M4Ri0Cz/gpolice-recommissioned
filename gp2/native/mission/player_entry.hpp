#pragma once

namespace woj::mission {
// Both entry points share flight startup, presentation, input and simulation.
int campaign_entry(int argc, char** argv);
int custom_entry(int argc, char** argv);
}
