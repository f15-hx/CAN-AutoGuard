
// Owner: M3

#include <cstdio>
#include "DbcParser.h"

#define CHECK(x) do { if (!(x)) { puts("FAIL: " #x); return 1; } } while (0)

int main()
{
    DbcParser parser;

    CHECK(parser.load("busmaster/dbc/vehicle.dbc"));
    CHECK(!parser.all().empty());

    for (const auto& item : parser.all())
    {
        CHECK(item.second.id == item.first);
        CHECK(item.second.dlc <= 8);
    }

    puts("DBC Parser tests passed");
    return 0;
}

