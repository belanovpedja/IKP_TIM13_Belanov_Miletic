/**
 * @file test_session.cpp
 * @brief Izlazni red: spajanje obavestenja o propustenim porukama.
 */
#include "TestFramework.h"
#include "Session.h"

static void Ignore(Session*, void*) {}

TEST(session_spaja_obavestenja_o_propustenim)
{
    Session* session = new Session(INVALID_SOCKET, Ignore, NULL);
    for (uint64_t id = 1; id <= 3; ++id) session->PushOwned(Message::Deliver("g", id, "x", 1));
    session->ReplaceWithNotice("g", 1);
    session->ReplaceWithNotice("g", 2);

    Message* m = session->Next();
    REQUIRE(m != NULL);
    CHECK(m->Type() == MSG_MISSED_NOTICE && m->First() == 1 && m->Id() == 2);
    m->Release();
    m = session->Next();
    REQUIRE(m != NULL);
    CHECK(m->Type() == MSG_DELIVER && m->Id() == 3);
    m->Release();
    CHECK(session->Next() == NULL);

    session->PushOwned(Message::Deliver("g", 4, "x", 1)); /* kraj reda je ispravan posle brisanja */
    m = session->Next();
    REQUIRE(m != NULL);
    CHECK(m->Id() == 4);
    m->Release();
    CHECK(session->Next() == NULL);

    session->Release(); /* referenca iz prvog ready poziva */
    session->Release(); /* referenca iz drugog */
    session->Release(); /* nasa */
}
