# CompactPool

CompactPool is a C++20 object pool for Windows and Linux. It stores objects in slabs with a client-selected capacity (256 object slots by default). Keep a handle for as long as you need to identify an object, and pin it when you need its address. After erasing objects, you can compact the pool to reclaim empty slabs while keeping surviving handles valid.

## Quick start

Use CMake’s built-in `FetchContent` module to fetch CompactPool from GitHub and build it alongside your application. Save this as `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.21)
project(MyApplication LANGUAGES CXX)

include(FetchContent)

FetchContent_Declare(
    CompactPool
    GIT_REPOSITORY https://github.com/TheMaster3558/CompactPool.git
    GIT_TAG v0.1.0
)
FetchContent_MakeAvailable(CompactPool)

add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE CompactPool::compactpool)
```

Save the example below as `main.cpp` beside `CMakeLists.txt`. It creates a player and an enemy, erases the enemy, then uses the original player handle to update the player's health after compaction.

```cpp
#include <compactpool/pool.hpp>

struct Entity {
    int health = 100;
    float x = 0, y = 0, z = 0;
};

int main() {
    compact::Pool<Entity> pool;
    auto player = pool.create();
    auto enemy = pool.create();

    if (!pool.erase(enemy)) {
        return 1;
    }
    (void)pool.compact({.maxMoves = 100});

    {
        auto entity = pool.pin(player);
        entity->health = 50;
    } // Leaving this scope destroys the guard and releases its pin.

    // The player is still alive. With its last pin released, erase succeeds.
    return pool.erase(player) ? 0 : 1;
}
```

## API reference

Include [compactpool/pool.hpp](compactpool/pool.hpp). All types below belong to the `compact` namespace.

### `struct compact::Handle`

A copyable identifier for a pool entry. Use a handle with the pool that created it. Independent pools can issue identical handles.

<dl>
  <dt><strong><code>uint32_t index</code></strong></dt>
  <dd>
    <p>Index of the entry within its pool.</p>
  </dd>
  <dt><strong><code>uint32_t generation</code></strong></dt>
  <dd>
    <p>Generation of the entry when the handle was issued. Erasing the object increments the entry’s generation, invalidating outstanding handles.</p>
  </dd>
</dl>

### `class compact::Pool<T>`

Owns objects of type `T` and destroys any remaining objects when the pool is destroyed. Keep the pool alive and at the same address while a pin guard exists.

<dl>
  <dt><strong><code>Pool()</code></strong></dt>
  <dd>
    <p>Creates an empty pool with 256 slots per slab.</p>
  </dd>
  <dt><strong><code>explicit Pool(uint32_t slabCapacity)</code></strong></dt>
  <dd>
    <p>Creates an empty pool with a fixed capacity for each slab.</p>
    <dl>
      <dt>Parameters</dt><dd><code>slabCapacity</code> — Number of object slots per slab.</dd>
      <dt>Throws</dt><dd><code>std::invalid_argument</code> if <code>slabCapacity</code> is zero.</dd>
    </dl>
  </dd>
  <dt><strong><code>uint32_t slabCapacity() const noexcept</code></strong></dt>
  <dd>
    <dl>
      <dt>Returns</dt><dd>Number of object slots per slab in this pool.</dd>
    </dl>
  </dd>
  <dt><strong><code>template&lt;typename... Args&gt; Handle create(Args&amp;&amp;... args)</code></strong></dt>
  <dd>
    <p>Constructs a <code>T</code> in place. If construction throws, the pool releases the slot and entry and propagates the exception.</p>
    <dl>
      <dt>Parameters</dt><dd><code>args</code> — Arguments forwarded to the constructor of <code>T</code>.</dd>
      <dt>Returns</dt><dd>A handle to the new object.</dd>
      <dt>Throws</dt><dd><code>std::invalid_argument</code> if <code>alignof(T)</code> does not divide the platform page size.</dd>
    </dl>
  </dd>
  <dt><strong><code>bool valid(Handle h) const noexcept</code></strong></dt>
  <dd>
    <p>Checks the index, generation, and live state of the entry identified by <code>h</code>.</p>
    <dl>
      <dt>Returns</dt><dd><code>true</code> if all three checks succeed.</dd>
    </dl>
  </dd>
  <dt><strong><code>Pinned&lt;T&gt; pin(Handle h)</code></strong></dt>
  <dd>
    <p>Pins the object identified by <code>h</code>. Multiple guards can pin the same object.</p>
    <dl>
      <dt>Returns</dt><dd>A guard that keeps the object at a stable address.</dd>
      <dt>Throws</dt><dd><code>std::invalid_argument</code> if <code>h</code> is invalid or stale.</dd>
    </dl>
  </dd>
  <dt><strong><code>bool erase(Handle h)</code></strong></dt>
  <dd>
    <p>Destroys the object identified by <code>h</code> and invalidates its handle on success.</p>
    <dl>
      <dt>Returns</dt><dd><code>true</code> on success, or <code>false</code> if the handle is invalid or the object has outstanding pins.</dd>
    </dl>
  </dd>
  <dt><strong><code>void unpin(Handle h)</code></strong></dt>
  <dd>
    <p>Releases one pin on the object identified by <code>h</code>. Each guard calls this automatically on destruction. Manually releasing a guard’s pin causes a second release when the guard is destroyed. The pool does not check for a zero pin count.</p>
    <dl>
      <dt>Throws</dt><dd><code>std::invalid_argument</code> if <code>h</code> is invalid or stale.</dd>
    </dl>
  </dd>
  <dt><strong><code>CompactResult compact(CompactOptions options = {})</code></strong></dt>
  <dd>
    <p>Moves unpinned objects from sparser slabs into more occupied slabs, then releases empty slabs. <code>T</code> must be nothrow move-constructible and nothrow destructible.</p>
    <dl>
      <dt>Parameters</dt><dd><code>options</code> — Move budget for this call. The default is 100 moves.</dd>
      <dt>Returns</dt><dd>Move and storage-release counts for this call.</dd>
    </dl>
  </dd>
</dl>

### `class compact::Pinned<T>`

A guard returned by `Pool<T>::pin`. While the guard owns its pin, the object’s address stays stable and erasure fails. Move construction transfers the pin. Copying and assignment are disabled. After the last guard is destroyed, pin the handle again before accessing the object.

<dl>
  <dt><strong><code>T&amp; operator*() const noexcept</code></strong></dt>
  <dd>
    <p>Returns a reference to the pinned object.</p>
  </dd>
  <dt><strong><code>T* operator-&gt;() const noexcept</code></strong></dt>
  <dd>
    <p>Returns a pointer to the pinned object for member access.</p>
  </dd>
</dl>

### `struct compact::CompactOptions`

Controls a single call to `Pool<T>::compact`.

<dl>
  <dt><strong><code>uint32_t maxMoves = 100</code></strong></dt>
  <dd>
    <p>Maximum number of object moves. Set to zero to release already-empty slabs without moving objects.</p>
  </dd>
</dl>

### `struct compact::CompactResult`

Reports the work performed by a single call to `Pool<T>::compact`.

<dl>
  <dt><strong><code>uint32_t objectsMoved</code></strong></dt>
  <dd>
    <p>Number of objects relocated.</p>
  </dd>
  <dt><strong><code>uint32_t slabsReleased</code></strong></dt>
  <dd>
    <p>Number of empty slabs released.</p>
  </dd>
  <dt><strong><code>std::size_t bytesReleased</code></strong></dt>
  <dd>
    <p>Object-storage capacity released, calculated as <code>slabsReleased × slabCapacity() × sizeof(T)</code>. Excludes page rounding and allocator metadata.</p>
  </dd>
</dl>

## How CompactPool works

### Motivation: reclaiming space after scattered deletions

Imagine a game that creates a wave of enemies, then removes most of them. Each erased enemy leaves a slot that a future entity can reuse. If a few survivors occupy different slabs, each of those slabs still needs its backing memory. A wave that peaked at thousands of entities can leave many nearly empty slabs behind.

CompactPool lets the game store a small handle for each entity and borrow its address only while updating it. Between updates, the game can call `compact()` to move survivors together and release whole slabs. The trade-off is one handle-table lookup when acquiring a pin, plus the cost of the moves the game chooses to perform. The quickstart has only two entities in a single slab, so its compaction call has nothing to move. The multi-slab example below shows when the call pays off.

### Memory layout before and after compaction

Each row below is a separate slab. Read its four slots from left to right in address order. Letters identify objects so you can follow the same survivor across all three snapshots.

```mermaid
block-beta
    columns 5
    original["1. Originally allocated · 12 live objects · 3 mapped slabs"]:5
    space slot0["Slot 0"] slot1["Slot 1"] slot2["Slot 2"] slot3["Slot 3"]
    s0["Slab 0"] a0["A"] b0["B"] c0["C"] d0["D"]
    s1["Slab 1"] e0["E"] f0["F"] g0["G"] h0["H"]
    s2["Slab 2"] i0["I"] j0["J"] k0["K"] l0["L"]

    fragmented["2. After eight erases · 4 live objects · 3 mapped slabs"]:5
    s3["Slab 0"] a1["A"] b1["B"] c1["free"] d1["free"]
    s4["Slab 1"] e1["free"] f1["free"] g1["G"] h1["free"]
    s5["Slab 2"] i1["free"] j1["free"] k1["K"] l1["free"]

    packed["3. After two moves · 4 live objects · 1 mapped slab"]:5
    s6["Slab 0"] a2["A"] b2["B"] g2["G"] k2["K"]
    s7["Slab 1"] released1["Mapping released"]:4
    s8["Slab 2"] released2["Mapping released"]:4

    classDef survivor fill:#d7f0df,stroke:#39744b,color:#142e1e
    classDef hole fill:#fff3cf,stroke:#907327,color:#48380e
    classDef released fill:#e5e7eb,stroke:#6b7280,color:#30343c
    class a0,b0,g0,k0,a1,b1,g1,k1,a2,b2,g2,k2 survivor
    class c1,d1,e1,f1,h1,i1,j1,l1 hole
    class released1,released2 released
```

After the erases, slots marked **free** can accept new objects immediately. G still occupies slab 1 and K occupies slab 2, so both slabs remain mapped. With G and K unpinned, compaction can move them into slab 0's two holes and return both empty mappings to the OS. A and B stay at their original addresses. All four survivors keep their handles.

### From a handle to an object

Follow G from the memory diagram. Suppose its handle is `{index: 7, generation: 3}`. To find G, the pool checks that entry 7 is alive and its generation is 3, then reads the slab and slot from that entry.

```mermaid
block-beta
    columns 5
    handle["G's handle<br/>index 7, generation 3"] space entry["Entry 7 · alive<br/>generation 3<br/>slab 1, slot 2"] space objectG["Slab 1, slot 2<br/>G"]
    handle --> entry
    entry --> objectG
    classDef survivor fill:#d7f0df,stroke:#39744b,color:#142e1e
    class objectG survivor
```

**Creation.** The pool reserves an entry and a free slot, allocating a slab if needed. It constructs the object in place, records its location, then returns the handle. If the constructor throws, the entry and slot go back on their free lists.

**Erasure.** Erasing G destroys the object, frees its slot, and increments the entry's generation. A new entity using entry 7 gets generation 4. Handles are specific to the pool that issued them. The 32-bit generation wraps after 2³² erasures of the same entry, at which point an old generation can match again.

### What a pin protects

A pin guard stores a `T*` pointing directly to G. Both guards below hold the same address. When guard B goes out of scope, guard A still pins G in slot 2. G can move or be erased once guard A also goes out of scope.

```mermaid
block-beta
    columns 5
    slab["Slab 1"] h0["Slot 0"] h1["Slot 1"] h2["Slot 2"] h3["Slot 3"]
    row["Contents"] a["free"] b["free"] pinnedG["G · pinned"] c["free"]
    space:5
    space:2 guardA["Guard A · T*"] space guardB["Guard B · T*"]
    guardA --> pinnedG
    guardB --> pinnedG
    classDef pinned fill:#dce9ff,stroke:#40639a,color:#182d50
    classDef hole fill:#fff3cf,stroke:#907327,color:#48380e
    class pinnedG pinned
    class a,b,c hole
```

Other unpinned objects in G's slab can still move. Keep pointers and references obtained from a guard within its lifetime, and use the handle to access G again later. The pool must outlive its guards and stay at the same address. Sharing a pool across threads requires external synchronization, including access through guards.

### How a compaction pass moves objects

The first move takes G from slab 1 to a free slot in slab 0. Compare slot 2 in each slab. K stays in slab 2 until the next move.

```mermaid
block-beta
    columns 5
    space h0["Slot 0"] h1["Slot 1"] h2["Slot 2"] h3["Slot 3"]
    before["Before the move"]:5
    dst0["Slab 0"] a0["A"] b0["B"] dest["free"] c0["free"]
    src0["Slab 1"] d0["free"] e0["free"] oldG["G"] f0["free"]
    space:5
    space:3 entryBefore["Entry 7<br/>slab 1, slot 2"] space
    after["After the move"]:5
    space:3 entryAfter["Entry 7<br/>slab 0, slot 2"] space
    space:5
    dst1["Slab 0"] a1["A"] b1["B"] newG["G"] c1["free"]
    src1["Slab 1"] d1["free"] e1["free"] vacated["free"] f1["free"]
    entryBefore --> oldG
    entryAfter --> newG
    classDef survivor fill:#d7f0df,stroke:#39744b,color:#142e1e
    classDef hole fill:#fff3cf,stroke:#907327,color:#48380e
    class oldG,newG survivor
    class dest,c0,d0,e0,f0,c1,d1,e1,vacated,f1 hole
```

1. **Pick two slabs.** Among partially occupied slabs, the pool picks a sparsest source with a movable object and a fullest destination with room. It moves objects only when the destination holds more objects than the source.
2. **Move G.** The source slot records G's entry index. The pool checks that entry for pins, constructs G in the destination slot, updates the entry's location, then destroys the moved-from object and frees the source slot. With a second move available, it repeats the process for K, filling slab 0's last slot.
3. **Release empty slabs.** Once the move budget runs out or no eligible pair remains, the pool releases every empty slab. In this example, a budget of one frees one slab and a budget of two frees both. A budget of zero still releases slabs that were already empty. The budget limits moves. Scanning slabs and slots also takes time.

Calling `compact()` requires nonthrowing move construction and destruction. Moving must also preserve the meaning of the object. For example, an entity that caches a pointer to one of its own members needs a move constructor that rebinds that pointer. Store handles for links between pooled entities so those links survive relocation.

### What the pool returns to the operating system

Each slab owns a separate page-rounded mapping for its object storage. Linux acquires and releases it with `mmap` and `munmap`. Windows uses `VirtualAlloc` and `VirtualFree`. When a slab empties and is released, its position in the pool's slab list becomes available for reuse. Other slab indices stay valid. Destroying the pool also destroys every remaining live object and releases its slab storage.

In the four-slot example, `CompactResult` reports two moves, two slabs released, and `8 * sizeof(T)` bytes released. That byte count measures object-slot capacity. Page rounding, metadata, and which pages were resident affect how much the process's resident memory changes.

To measure that difference, run `compactpool_benchmark pool 100000` and `compactpool_benchmark compact 100000` in separate processes. Both use the same seeded workload of 128-byte objects and erase 90% of them. Compare compaction time, slabs released, and resident memory after deletion and after compaction. The `heap` and `pmr` modes run the same workload with ordinary allocation and `std::pmr::unsynchronized_pool_resource`.
