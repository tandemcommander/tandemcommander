// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 514: Disk Map's block store. Its table held 256 block pointers and the 257th was
// written behind it; here behind the store there is a guard, so the old code fails the test
// without taking the process with it.
static void TestDiskMapBlocks514()
{
    struct
    {
        CRegionAllocator store{64};
        void* guard[512] = {};
    } s;

    const int count = 600; // two items of 24 bytes in a block of 64: 300 blocks
    std::vector<BYTE*> items;
    for (int i = 0; i < count; i++)
    {
        BYTE* p = (BYTE*)s.store.Allocate(24);
        CHECK(p != NULL);
        if (p == NULL)
            return;
        memset(p, i & 0xFF, 24);
        items.push_back(p);
    }
    bool guardOk = true;
    for (void* g : s.guard)
        guardOk = guardOk && g == NULL;
    CHECK(guardOk); // nothing was written behind the store
    if (!guardOk)
        return;
    CHECK(items[1] == items[0] + 24);                                           // the same block
    CHECK(std::set<BYTE*>(items.begin(), items.end()).size() == (size_t)count); // every item its own place
    bool dataOk = true;
    for (int i = 0; i < count; i++)
        for (int j = 0; j < 24; j++)
            dataOk = dataOk && items[i][j] == (BYTE)(i & 0xFF);
    CHECK(dataOk);

    // the blocks are used again, in the same order, after FreeAll(FALSE)
    s.store.FreeAll(FALSE);
    bool reused = true;
    for (int i = 0; i < count; i++)
        reused = reused && s.store.Allocate(24) == items[i];
    CHECK(reused);
    CHECK(std::find(items.begin(), items.end(), (BYTE*)s.store.Allocate(24)) == items.end()); // and then it grows

    // ... and released by FreeAll(TRUE), the store stays usable
    s.store.FreeAll(TRUE);
    CHECK(s.store.Allocate(24) != NULL);

    // what does not fit a block is refused and changes nothing
    bool thrown = false;
    try
    {
        s.store.Allocate(65);
    }
    catch (const std::bad_alloc&)
    {
        thrown = true;
    }
    CHECK(thrown);
    BYTE* a = (BYTE*)s.store.Allocate(8);
    CHECK(a != NULL && s.store.Allocate(8) == a + 8);

    // a block that cannot be allocated: a refusal every time, never a pointer
    CRegionAllocator big((size_t)1 << 62);
    int refused = 0;
    for (int i = 0; i < 3; i++)
    {
        try
        {
            big.Allocate(24);
        }
        catch (const std::bad_alloc&)
        {
            refused++;
        }
    }
    CHECK(refused == 3);
    big.FreeAll(FALSE);
    big.FreeAll(TRUE);
}
