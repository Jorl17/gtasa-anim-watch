/* AppRecipes.AnimWatch.asi: logs which animation files GTA San Andreas 1.0 US loads and unloads, to help find the
 * cause of crashes in the animation update.
 *
 * Animations come in blocks, one per .ifp file. CAnimManager::LoadAnimFile reads a file into its block, and
 * CAnimManager::RemoveAnimBlock frees the animations of a block. When a block is freed while a ped or a vehicle still
 * plays one of its animations, the next animation update reads freed memory and the game crashes in
 * RpAnimBlendClumpUpdateAnimations. So before each unload we look through every ped and vehicle for an animation from
 * that block, and log each one we find, with its model.
 *
 * A slot of a pool can be marked as used while its entity is being created or deleted, with pointers that are not
 * valid yet. We check every pointer we follow with IsBadReadPtr before reading through it.
 *
 * The log is AppRecipes.AnimWatch.log, next to the .asi. We only read game data and change no behaviour. */

#include <windows.h>
#include "plugin_log.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define LOAD_ANIM_FILE 0x4D47F0    /* CAnimManager::LoadAnimFile(RwStream *, bool, const char (*)[32]), cdecl */
#define REMOVE_ANIM_BLOCK 0x4D3F40 /* CAnimManager::RemoveAnimBlock(int index), cdecl */
#define CLUMP_FIRST_ASSOCIATION 0x4D15E0 /* RpAnimBlendClumpGetFirstAssociation(RpClump *), cdecl */
#define ANIMATIONS 0xB4EA40        /* CAnimManager::ms_aAnimations, 2500 CAnimBlendHierarchy of 0x18 bytes */
#define ANIM_BLOCKS 0xB5D4A0       /* CAnimManager::ms_aAnimBlocks */
#define ANIM_BLOCK_COUNT 0xB4EA30  /* CAnimManager::ms_numAnimBlocks */
#define PLAYER_PED 0xB7CD98        /* CWorld::Players[0].m_pPed */
#define MAX_BLOCKS 180
#define HIERARCHY_SIZE 0x18

typedef struct {
    char name[16];
    uint8_t loaded;
    uint8_t pad;
    int16_t refs;
    int32_t first_animation;
    uint32_t animation_count;
    int32_t group;
} AnimBlock;

/* CPool: the objects, then one byte per slot whose top bit is set when the slot is free, then the slot count. */
typedef struct {
    uint8_t *objects;
    uint8_t *flags;
    int32_t size;
} Pool;

typedef struct {
    uintptr_t pool; /* address of the CPools pointer */
    int entity_size;
    const char *what;
} EntityPool;

static const EntityPool kPools[] = {
    {0xB74490, 0x7C4, "ped"},
    {0xB74494, 0xA18, "vehicle"},
};

static const unsigned char kLoadAnimFileStart[6] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
static const unsigned char kRemoveAnimBlockStart[5] = {0xA1, 0x28, 0xEA, 0xB4, 0x00};

static void (*g_load_anim_file)(void *stream, int compressed, const void *uncompressed);
static void (*g_remove_anim_block)(int index);
static void *(*const g_first_association)(void *clump) = (void *(*)(void *))CLUMP_FIRST_ASSOCIATION;
static char g_log[MAX_PATH];

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

static AnimBlock *blocks(void) { return (AnimBlock *)ANIM_BLOCKS; }

static int block_count(void) {
    uint32_t n = *(uint32_t *)ANIM_BLOCK_COUNT;
    return n > MAX_BLOCKS ? MAX_BLOCKS : (int)n;
}

static int readable(const void *p, size_t size) { return p && !IsBadReadPtr(p, size); }

/* Log every entity that plays an animation of `block` at this moment. */
static void report_users(const AnimBlock *block) {
    const uint8_t *first = (const uint8_t *)ANIMATIONS + block->first_animation * HIERARCHY_SIZE;
    const uint8_t *end = first + block->animation_count * HIERARCHY_SIZE;
    void *player = *(void **)PLAYER_PED;
    for (size_t p = 0; p < sizeof kPools / sizeof kPools[0]; p++) {
        const Pool *pool = *(Pool **)kPools[p].pool;
        if (!pool) continue;
        for (int i = 0; i < pool->size; i++) {
            if (pool->flags[i] & 0x80) continue;
            uint8_t *entity = pool->objects + i * kPools[p].entity_size;
            uint8_t *rw = *(uint8_t **)(entity + 0x18); /* CEntity::m_pRwObject */
            if (!readable(rw, 0x40) || rw[0] != 2) continue; /* rpCLUMP, with its plugin data */
            uint8_t *assoc = g_first_association(rw);
            for (int guard = 0; assoc && guard < 64; guard++) {
                if (!readable(assoc, 0x18)) break;
                const uint8_t *hierarchy = *(const uint8_t **)(assoc + 0x14); /* m_BlendHier */
                if (hierarchy >= first && hierarchy < end) {
                    log_line("  STILL IN USE: %s%s %d (model %d) plays animation %d of this block (hash 0x%08X).",
                             entity == player ? "the player, " : "", kPools[p].what, i, *(int16_t *)(entity + 0x22),
                             (int)((hierarchy - first) / HIERARCHY_SIZE), *(const uint32_t *)hierarchy);
                }
                uint8_t *next = *(uint8_t **)(assoc + 4); /* m_Link.next, the m_Link of the next association */
                assoc = next ? next - 4 : NULL;
            }
        }
    }
}

static void load_anim_file_hook(void *stream, int compressed, const void *uncompressed) {
    uint8_t before[MAX_BLOCKS];
    int n = block_count();
    for (int i = 0; i < n; i++) before[i] = blocks()[i].loaded;
    g_load_anim_file(stream, compressed, uncompressed);
    int after = block_count();
    for (int i = 0; i < after; i++) {
        if (blocks()[i].loaded && (i >= n || !before[i]))
            log_line("Loaded %s (block %d, %u animations).", blocks()[i].name, i, blocks()[i].animation_count);
    }
}

static void remove_anim_block_hook(int index) {
    if (index >= 0 && index < block_count()) {
        const AnimBlock *block = &blocks()[index];
        log_line("Unloading %s (block %d, %d references).", block->name, index, block->refs);
        report_users(block);
    } else {
        log_line("Unloading block %d, which is not a known block.", index);
    }
    g_remove_anim_block(index);
}

static int write_code(unsigned char *at, const void *bytes, size_t size) {
    DWORD old;
    if (!VirtualProtect(at, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(at, bytes, size);
    VirtualProtect(at, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, size);
    return 1;
}

/* Put a jump to `hook` at `target`, whose first `stolen` bytes are `start`: whole instructions without relative
 * addresses, so they run unchanged in the trampoline. Returns the trampoline, or NULL. */
static void *hook_function(uintptr_t target_address, const unsigned char *start, int stolen, void *hook,
                           const char *what) {
    unsigned char *target = (unsigned char *)target_address;
    if (memcmp(target, start, stolen) != 0) {
        log_line("%s starts with bytes we do not know, maybe another mod hooks it: not watched.", what);
        return NULL;
    }
    unsigned char *tramp = VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return NULL;
    memcpy(tramp, target, stolen);
    tramp[stolen] = 0xE9;
    *(int *)(tramp + stolen + 1) = (int)((target + stolen) - (tramp + stolen + 5));
    unsigned char jump[5] = {0xE9};
    *(int *)(jump + 1) = (int)((unsigned char *)hook - (target + 5));
    if (!write_code(target, jump, sizeof jump)) return NULL;
    log_line("Watching %s.", what);
    return tramp;
}

static void install(HINSTANCE self) {
    char path[MAX_PATH];
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    while (n > 0 && path[n - 1] != '\\') n--;
    path[n] = 0;
    snprintf(g_log, sizeof g_log, "%sAppRecipes.AnimWatch.log", path);
    log_line("Game started.");
    g_load_anim_file = (void (*)(void *, int, const void *))hook_function(
        LOAD_ANIM_FILE, kLoadAnimFileStart, sizeof kLoadAnimFileStart, (void *)load_anim_file_hook,
        "CAnimManager::LoadAnimFile");
    g_remove_anim_block = (void (*)(int))hook_function(REMOVE_ANIM_BLOCK, kRemoveAnimBlockStart,
                                                       sizeof kRemoveAnimBlockStart, (void *)remove_anim_block_hook,
                                                       "CAnimManager::RemoveAnimBlock");
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        install(self);
    }
    return TRUE;
}
