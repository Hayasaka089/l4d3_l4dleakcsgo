#include "../../game/client/terror/gameui/mod/SplitScreenSelectionState.h"
using namespace LocalSurvivorSelection;
#define CHECK(expression) if (!(expression)) return __LINE__
int main()
{
    State party;
    CHECK(!party.AllReady());
    CHECK(!party.Move(3, 1) && !party.Confirm(3));
    party.SetConnection(0, true, 100);
    party.SetConnection(2, true, 200); // Physical IDs need not be contiguous.
    CHECK(party.Count() == 2 && !party.players[1].connected);
    CHECK(party.players[0].character != party.players[2].character);
    CHECK(party.Confirm(0) && party.Confirm(2) && party.AllReady());
    CHECK(!party.Move(0, 1));
    party.Unready(2);
    CHECK(!party.AllReady());
    for (int i = 0; i < 8; ++i)
    { party.Move(2, 1); CHECK(party.players[2].character != party.players[0].character); }
    party.SetConnection(1, true, 300);
    party.SetConnection(3, true, 400);
    CHECK(party.Count() == 4);
    for (int i = 0; i < 4; ++i) CHECK(!party.players[i].ready);
    // With all four players connected, unconfirmed previews remain movable.
    CHECK(party.Move(0, 1));
    party.players[0].character = party.players[1].character;
    CHECK(party.Confirm(0));
    CHECK(!party.Confirm(1)); // Same-frame confirms cannot reserve twice.
    CHECK(party.Move(1, 1) && party.Confirm(1));
    party.SetConnection(0, false, 0);
    CHECK(!party.players[0].ready && !party.players[1].ready && !party.AllReady());
    CHECK(!party.Confirm(0) && !party.Move(0, 1));
    party.SetConnection(0, true, 999); // Reused controller, different profile.
    CHECK(party.players[0].identity == 999 && !party.players[0].ready);
    for (int i = 0; i < 4; ++i) party.players[i].character = i;
    for (int i = 0; i < 4; ++i) CHECK(party.Confirm(i));
    CHECK(party.AllReady());
    party.SetConnection(2, true, 201);
    CHECK(!party.AllReady() && !party.players[2].ready);
    CHECK(!party.SetConnection(9, true, 123));
    CHECK(!party.Move(-1, 1) && !party.Confirm(4));
    return 0;
}
