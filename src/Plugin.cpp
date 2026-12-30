#include "dk2ml.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

DK2ML_PLUGIN_MANIFEST(DK2ML_API_VERSION, "JSOTF", "0.8.8", "SuperMaxLightningBall", "", 116);

namespace {
const DK2ML_API* api;
using dk2ml::Field;
using dk2ml::Fn;
constexpr int kMaxRoster = 32;
constexpr int kMaxFormationTeams = 32;

// Joining appends native temporary slots. Cycling changes visibility only;
// neither action rewrites the mission squad id or existing slot links.
dk2ml::Global<void*> gameGui{"g_pGameGUI"};
dk2ml::Global<void*> gameClient{"g_pGameClient"};
dk2ml::Global<void*> guiManager{"g_pGUIManager"};
dk2ml::Global<void*> objectLibrary{"g_pObjectLibrary"};
void* squadList;
Fn<bool(void*)> coop{"GameClient::Net_IsCoopGame"};
Fn<void*(void*)> campaign{"GameClient::GetCampaignForCurrentMap"};
Fn<void*()> getListPanel{"GetSquadsListPanel"};
Fn<void(void*, void*)> fillList{"GameGUI::Squads_UpdateList"};
Fn<void(void*, void*, void*)> relinkSquadCard{"GUI::Checkbox::UpdatePointerReferences"};
Fn<void(void*, void*)> fillDetails{"GameGUI::Squad_UpdateDetailsPage"};
Fn<void*(void*, const void*)> findHashed{"?FindChild@Item@GUI@@QEAAPEAV12@AEBVHashedString@@@Z"};
Fn<void(void*, unsigned, const void*)> guiEvent{"GameGUI::OnEvent"};
Fn<uint32_t(void*, void*)> readSelection{"GameGUI::Squads_GetSquadIdFromSelectionChangedEvent"};
Fn<void(void*, void*)> deleteItem{"GUIManager::DeleteItem"};
// Equipment editing is intentionally left to the game's original customization flow.
Fn<void*(void*)> destroy{"GameGUI::Deploy_Destroy"};
Fn<void*(void*)> cloneItem{"?Clone@Item@GUI@@QEBAPEAV12@XZ"};
Fn<void(void*, const char*)> nameItem{"?SetName@Item@GUI@@UEAAXPEBD@Z"};
Fn<void(void*, void*)> buildNativeSquad{"GameGUI::Deploy_InitSquad"};
// Hook targets only: their original calls remain wholly native.
Fn<void(void*)> refreshDeployment{"GameGUI::Deploy_Update"};
Fn<void()> updateHumanTooltip{"UpdateHumanTooltip"};
Fn<void(void*, size_t)> freeGameSlot{"??3@YAXPEAX_K@Z"}; // Stock sized operator delete, also used for cloned troopers.
Fn<void*(const void*)> cloneTrooper{"Roster::Trooper::Clone"};
Fn<void(void*)> destroyTrooper{"Roster::Trooper::~Trooper"};
Fn<void(void*, int)> reserveSlots{"?Reserve@?$List@PEAUsDeploySlot@GameGUI@@@@QEAAXH@Z"};
Fn<void(void*, void*)> placeTrooper{"GameGUI::sDeploySlot::Deploy"};
Fn<void(void*)> withdrawTrooper{"GameGUI::sDeploySlot::Undeploy"};
Fn<bool(void*)> ownsMapSlot{"GameGUI::sDeploySlot::IsOurs"};
Fn<bool(void*, void*)> allowsTrooper{"TrooperPassesDeployConstraints"};
Fn<int(void*)> usedSupply{"GameGUI::Deploy_GetNumSupplyDeployed"};
Fn<void*(void*, const void*)> findClass{"ObjectLibrary::GetTrooperClass"};
Fn<void*(void*, uint32_t)> getMapSlotEntity{"GameClient::GetEntity<DeploySlot_Client>"};
struct WorldPoint { float x, y, z; };
Field<void*> currentMap{"GameCommon", "m_pMap"};
Field<const char*> mapPath{"Map", "m_szXMLFileName"};
Field<uint32_t> mapHash{"Map", "m_xmlHash"};
Field<uint32_t> clientFlags{"GameClient", "m_flags"};
Field<char> defaultHumans{"GameGUI", "m_deployDefaultHumans"};
Field<int> listElements{"List<unsigned int>", "m_elements"};
Field<int> classSupply{"ArmyOrg::TrooperClass", "supply"};
Field<char> mapSlotInfo{"GameGUI::sDeploySlot", "map"};
Field<uint32_t> mapSlotEntityId{"GameGUI::sDeploySlot::<unnamed-tag>::<unnamed-type-map>", "entityId"};
Field<WorldPoint> mapSlotOrigin{"GameGUI::sDeploySlot::<unnamed-tag>::<unnamed-type-map>", "origin"};
Field<void*> deployedEntityTrooper{"DeploySlot_Client", "m_pTrooper"};
struct Point { float x, y; };
struct Size { int x, y; };
Field<Point> guiCursor{"GUIManager", "m_cursor"};
Field<int> guiWidth{"GUIManager", "m_width"};
Field<int> guiHeight{"GUIManager", "m_height"};
Field<Point> screenOrigin{"GUI::Item", "m_globalOrigin"};
Field<Point> localOrigin{"GUI::Item", "m_localOrigin"};
Field<Size> itemSize{"GUI::Item", "m_size"};
Field<char> itemName{"GUI::Item", "m_hashedName"};
Field<uint32_t> nameHash{"HashedString", "m_hash"};
Field<bool> acceptInput{"GUI::Item", "m_bAcceptInput"};
Field<void*> eventOwner{"GUI::sEventParams", "owner"};
Field<void*> stockScreen{"GameGUI", "m_pSquadsScreen"};
Field<void*> deployScreen{"GameGUI", "m_pDeployScreen"};
Field<void*> humanTooltip{"GameGUI", "m_pHumanTooltip"};
Field<char> deploySlots{"GameGUI", "m_deploySlots"};
Field<char> selection{"GameGUI", "m_deploySelection"};
Field<uint32_t> hostId{"GameGUI", "m_deployedSquadId"};
Field<uint32_t> squadId{"Roster::Squad", "id"};
Field<char> squadName{"Roster::Squad", "name"};
Field<char> squadUnit{"Roster::Squad", "unit"};
Field<int32_t> squadCount{"Roster::Squad", "numInRoster"};
Field<char> roster{"Roster::Squad", "roster"};
Field<char> personId{"Roster::Trooper", "id"};
Field<char> personName{"sHumanId", "name"};
Field<char> personClass{"Roster::Trooper", "className"};
Field<int32_t> personStats{"Roster::Trooper", "stats"};
Field<char> personUpgrades{"Roster::Trooper", "upgrades"};
Field<bool> isMap{"GameGUI::sDeploySlot", "isMapSlot"};
Field<void*> slotUI{"GameGUI::sDeploySlot", "pUI"};
Field<void*> link{"GameGUI::sDeploySlot", "pDeployedLink"};
Field<void*> slotTrooper{"GameGUI::sDeploySlot", "roster"};
dk2ml::TypeSize squadListSize{"List<Roster::Squad *>"};
dk2ml::TypeSize slotListSize{"List<GameGUI::sDeploySlot *>"};
dk2ml::TypeSize slotSize{"GameGUI::sDeploySlot"};
dk2ml::TypeSize trooperSize{"Roster::Trooper"};
dk2ml::TypeSize squadSize{"Roster::Squad"};
dk2ml::Enum runningState{"GameClient::eCGameState", "CGAMESTATE_RUNNING"};
dk2ml::Enum campaignMapFlag{"GameClient::eCGameFlags", "CGAMEFLAG_PLAYING_CAMPAIGN_MAP"};
dk2ml::Enum fatigueStat{"MapStats::eHumanStat", "fatigue"};
dk2ml::Enum humanStatCount{"MapStats::eHumanStat", "HUMAN_STAT_NUM_VALUES"};
dk2ml::Enum selectEvent{"GUI::Events::eEventType", "GUI_GAME_SQUADSCREEN_SELECTION_CHANGED"};
dk2ml::Enum editNameEvent{"GUI::Events::eEventType", "GUI_GAME_SQUADSCREEN_NAME_MODIFIED"};
dk2ml::Enum playPauseEvent{"GUI::Events::eEventType", "GUI_GAME_HUD_TOGGLE_PLAY_PAUSE"};
dk2ml::Enum cursorDown{"GUI::Item::eItemEventType", "EVENT_CURSOR_DOWN"};
dk2ml::Enum clickEvent{"GUI::Item::eItemEventType", "EVENT_CLICK"};

// The two pointer-list instantiations have this Win64 ABI. The game grows
// and owns the array; the plugin never replaces its backing storage itself.
struct PointerList { int32_t capacity; void** items; int32_t count; };
struct View { void** items = nullptr; int count = 0; };
PointerList ReadList(const void* p)
{
    PointerList out{};
    if (p) std::memcpy(&out, p, sizeof(out));
    return out;
}
View ReadView(const void* p, int ceiling)
{
    auto a = ReadList(p);
    if (a.count <= 0 || a.count > ceiling || a.capacity < a.count || !a.items) return {};
    return {a.items, a.count};
}
View Slots(void* gui) { return ReadView(&deploySlots(gui), 1024); }

struct FormationTeam { uint32_t id = 0; void* view = nullptr; int count = 0; };
std::array<FormationTeam, kMaxFormationTeams> formation;
int formationCount = 0, activeTeam = -1; // -1 is the original, unmodified deployment view.
// Only the current mission's saved squad IDs are held here. UI and slots are temporary.
std::vector<uint32_t> rememberedSquads;
bool restorePending = true;
uint32_t selectedSquadId = 0;
void* ownerGUI = nullptr;
enum class Mode { Closed, Pick, Roster };
Mode mode = Mode::Closed;
constexpr int kRosterPageSize = 5;
constexpr int kRosterPanelWidth = 404, kRosterPanelHeight = 364;
int rosterPage = 0;
struct RosterRow { void *root, *select, *label, *remove, *original, *active; };
struct UI {
    void *root = nullptr, *picker = nullptr, *views = nullptr, *viewTemplate = nullptr;
    void *prev = nullptr, *next = nullptr, *removeSquad = nullptr, *status = nullptr, *deploymentHud = nullptr;
    void *stockBanner = nullptr, *suppressedBanner = nullptr;
    void *plus = nullptr, *rosterButton = nullptr, *pickStatus = nullptr, *join = nullptr, *forget = nullptr;
    void *rosterPanel = nullptr, *rosterPageText = nullptr, *rosterPrev = nullptr, *rosterNext = nullptr;
    void* hoverSquadTemplate = nullptr;
    std::array<RosterRow, kRosterPageSize> rosterRows{};
    void *listPort = nullptr, *detailPort = nullptr, *nativeList = nullptr, *nativeDetails = nullptr;
    void *stockDetails = nullptr, *stockList = nullptr;
    std::array<void*, 4> menus{};
};
UI ui;
bool bound = false, retryBind = false, detailsDirty = false;
constexpr const char* kPickHint = "Select a squad, then click Join Mission.";
const char* pickMessage = kPickHint;
constexpr Point kStartPosition{-230.0f, 0.0f};
Point panelOrigin = kStartPosition, dragOffset{};
bool dragging = false;
int positionedWidth = 0, positionedHeight = 0;

std::filesystem::path ConfigPath(const wchar_t* name)
{
    const wchar_t* dir = api->GetConfigDir();
    return dir && *dir ? std::filesystem::path(dir) / name : std::filesystem::path{};
}

bool WriteConfig(const std::filesystem::path& file, std::string_view content)
{
    if (file.empty()) return false;
    auto staged = file;
    staged += L".tmp";
    std::ofstream out(staged, std::ios::binary | std::ios::trunc);
    if (out) {
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.close();
        if (out && MoveFileExW(staged.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
    }
    std::error_code ignored;
    std::filesystem::remove(staged, ignored);
    return false;
}

bool DecodeSquadIds(std::string_view contents, std::vector<uint32_t>& result)
{
    std::vector<uint32_t> parsed;
    for (int lines = 0; !contents.empty(); ++lines) {
        const auto end = contents.find('\n');
        if (end == std::string_view::npos || end == 0 || lines >= kMaxFormationTeams) return false;
        uint32_t id = 0;
        const auto converted = std::from_chars(contents.data(), contents.data() + end, id);
        if (converted.ec != std::errc{} || converted.ptr != contents.data() + end || !id) return false;
        if (std::find(parsed.begin(), parsed.end(), id) == parsed.end()) parsed.push_back(id);
        contents.remove_prefix(end + 1);
    }
    result = std::move(parsed);
    return true;
}

const char* Name(void* p) { return &personName(&personId(p)); }
int Count(void* squad)
{
    int n = squad ? squadCount(squad) : 0;
    return n > 0 && n <= kMaxRoster ? n : 0;
}
int FormationIndex(uint32_t id)
{
    for (int i = 0; i < formationCount; ++i) if (formation[i].id == id) return i;
    return -1;
}
void* FindSquad(uint32_t id)
{
    View all = ReadView(squadList, 512);
    for (int i = 0; i < all.count; ++i) if (all.items[i] && squadId(all.items[i]) == id) return all.items[i];
    return nullptr;
}
bool Visible(void* item)
{
    if (!item) return false;
    for (int depth = 0; item && depth < 24; ++depth) {
        if (!api->GuiIsShown(item)) return false;
        item = api->GuiParent(item);
    }
    return !item;
}
bool InSoloDeploy(void* gui)
{
    void* client = *gameClient;
    if (!bound || !gui || !client || !Visible(deployScreen(gui))) return false;
    for (void* menu : ui.menus) if (Visible(menu)) return false;
    // A campaign flag can be set even when the matching progress object is absent.
    return !(clientFlags(client) & static_cast<uint32_t>(campaignMapFlag.Get())) &&
           !api->IsGameMenuOpen() && !api->IsReplaying() && !coop(client) &&
           !campaign(client) && Slots(gui).count > 0;
}

bool InSoloPlacementView(void* gui)
{
    return gui && gui == *gameGui && Visible(ui.deploymentHud) &&
           api->GetGameState() == runningState.Get() && InSoloDeploy(gui);
}

bool SameIdentity(void* a, void* b)
{
    if (!a || !b) return false;
    return a == b || (std::strcmp(Name(a), Name(b)) == 0 &&
                     std::strcmp(&personClass(a), &personClass(b)) == 0);
}
bool HasCandidate(void** slots, int count, void* trooper)
{
    for (int i = 0; i < count; ++i) {
        void* s = slots[i];
        if (s && !isMap(s) && SameIdentity(slotTrooper(s), trooper)) return true;
    }
    return false;
}

void Show(void* element, bool on)
{
    if (element && (api->GuiIsShown(element) != 0) != on) api->GuiShow(element, on ? 1 : 0);
}
void HideFatigueBadge(void* portrait)
{
    if (portrait) Show(api->GuiFind(portrait, "#fatigued_status"), false);
}

void Text(void* element, const std::string& s)
{
    if (element) api->GuiSetText(element, s.c_str());
}
bool IsUnder(void* item, void* ancestor)
{
    if (!ancestor) return false;
    for (int i = 0; item && i < 24; ++i, item = api->GuiParent(item))
        if (item == ancestor) return true;
    return false;
}

std::vector<void*> Children(void* item)
{
    if (!item) return {};
    const int n = api->GuiChildren(item, nullptr, 0);
    if (n <= 0 || n > 2048) return {};
    std::vector<void*> children(n);
    children.resize(std::clamp(api->GuiChildren(item, children.data(), n), 0, n));
    return children;
}

void Place(void* item, Point p)
{
    if (!item) return;
    void* parent = api->GuiParent(item);
    const auto base = parent ? screenOrigin(parent) : Point{};
    const Point target{p.x - base.x, p.y - base.y};
    const auto current = localOrigin(item);
    if (std::abs(target.x - current.x) > 0.02f || std::abs(target.y - current.y) > 0.02f)
        api->GuiSetOrigin(item, target.x, target.y);
}

void* CloneInto(void* source, void* parent, const char* newName = nullptr)
{
    if (!source || !parent || !*guiManager) return nullptr;
    void* item = cloneItem(source);
    if (!item) return nullptr;
    if (newName) nameItem(item, newName);
    if (api->GuiAddChild(parent, item) == DK2ML_OK) return item;
    deleteItem(*guiManager, item);
    return nullptr;
}

void RunNativeBuild(void* gui, void* shell, void* squad)
{
    // Build 116's squad-only initializer uses this screen for presentation and
    // appends to m_deploySlots. It does not run Deploy_Init or touch map links.
    void*& screen = deployScreen(gui);
    void* original = screen;
    screen = shell;
#ifdef _MSC_VER
    __try { buildNativeSquad(gui, squad); }
    __finally { screen = original; }
#else
    try { buildNativeSquad(gui, squad); }
    catch (...) { screen = original; throw; }
    screen = original;
#endif
}

int AddFormationTeam(void* gui, void* squad)
{
    if (!gui || !Count(squad) || squadId(squad) == hostId(gui) || slotUI(&selection(gui)) ||
        (ownerGUI && ownerGUI != gui)) return -1;
    const uint32_t id = squadId(squad);
    const int known = FormationIndex(id);
    if (known >= 0) return known;
    if (formationCount >= kMaxFormationTeams) { pickMessage = "The joint force is full."; return -1; }
    void* original = deployScreen(gui);
    if (!original) return -1;
    void* banner = api->GuiFind(original, "#unit_header");
    void* templateSlot = api->GuiFind(original, "#roster_slot_template");
    void* missionSquad = FindSquad(hostId(gui));
    const auto before = ReadList(&deploySlots(gui));
    const int n = Count(squad);
    if (!banner || !templateSlot || !missionSquad || !before.items ||
        before.count <= 0 || before.capacity < before.count || before.count > 1024 - n) return -1;
    if (before.capacity < before.count + n) reserveSlots(&deploySlots(gui), before.count + n);
    const auto grown = ReadList(&deploySlots(gui));
    if (!grown.items || grown.count != before.count || grown.capacity < grown.count + n) return -1;

    void* shell = CloneInto(ui.viewTemplate, ui.views, "#cf_native_view");
    if (!shell) return -1;
    Show(shell, false);
    itemSize(shell) = itemSize(original);
    Place(shell, screenOrigin(original));
    void* copy = CloneInto(banner, shell, "#unit_header");
    if (!copy || !CloneInto(templateSlot, shell, "#roster_slot_template")) {
        deleteItem(*guiManager, shell);
        pickMessage = "Could not copy the deployment panel.";
        return -1;
    }
    // The stock banner also owns the unit roster layout. Remove the cloned
    // original unit (with its copied portraits), leaving only clean templates.
    if (*(&squadUnit(missionSquad))) {
        if (void* unit = api->GuiFind(copy, &squadUnit(missionSquad))) deleteItem(*guiManager, unit);
    }
    if (!api->GuiFind(copy, "#UnitTemplate") || !api->GuiFind(copy, "#SlotTemplate") ||
        !api->GuiFind(copy, "#deploy_squad_buttons")) {
        deleteItem(*guiManager, shell);
        pickMessage = "The roster layout template is missing.";
        return -1;
    }
    Show(copy, true); // shell itself stays hidden until the native slots are ready
    RunNativeBuild(gui, shell, squad);
    const auto built = ReadList(&deploySlots(gui));
    int kept = before.count;
    for (int i = before.count; i < built.count; ++i) {
        void* entry = built.items[i];
        // New slots are undeployed and always owned by the game allocator.
        // Filter only the freshly appended tail (including same-name repeats).
        if (entry && !isMap(entry) && !link(entry) && HasCandidate(built.items, kept, slotTrooper(entry))) {
            deleteItem(*guiManager, slotUI(entry));
            freeGameSlot(entry, slotSize.Get());
        } else built.items[kept++] = entry;
    }
    std::memcpy(&deploySlots(gui) + offsetof(PointerList, count), &kept, sizeof(kept));
    const int count = kept - before.count;
    if (count == 0) {
        deleteItem(*guiManager, shell);
        pickMessage = "No eligible squad members to add.";
        return -1;
    }
    Show(api->GuiFind(copy, "#deploy_squad_pick_button"), false);
    Show(api->GuiFind(copy, "#deploy_button_restore_previous"), false);
    if (InSoloPlacementView(gui)) {
        // The stock card builder may already have shown it, before the first refresh.
        for (int i = before.count; i < kept; ++i) {
            void* card = built.items[i];
            if (card && !isMap(card) && IsUnder(slotUI(card), shell)) HideFatigueBadge(slotUI(card));
        }
    }
    ownerGUI = gui;
    formation[formationCount] = {id, shell, count};
    api->Log("Added squad id=%u to formation: %d/%d native slots", id, count, n);
    return formationCount++;
}

struct MapKey {
    std::string path;
    uint32_t revision = 0, host = 0;
    bool SameMap(const MapKey& b) const { return path == b.path && revision == b.revision; }
    bool operator==(const MapKey& b) const { return SameMap(b) && host == b.host; }
};
struct Position {
    uint32_t squad = 0;
    std::string name, role;
    WorldPoint point{};
    bool SameMember(const Position& b) const { return squad == b.squad && name == b.name && role == b.role; }
    bool operator==(const Position& b) const {
        return SameMember(b) && point.x == b.point.x && point.y == b.point.y && point.z == b.point.z;
    }
};
constexpr size_t kPositionLimit = 256;
constexpr size_t kPlacementFileLimit = 65536;
MapKey formationKey, placementKey;
std::vector<Position> savedPositions, lastPositions;
void* positionOwner = nullptr;
bool positionsDirty = false;

MapKey CurrentMapKey(void* gui)
{
    void* client = *gameClient;
    if (!client || !gui) return {};
    void* map = currentMap(client);
    if (!map || !mapPath(map)) return {};
    const char* path = mapPath(map);
    size_t len = 0;
    while (len < 1024 && path[len]) ++len;
    if (!len || len == 1024) return {};
    std::string name(path, len);
    if (name.find_first_of("\r\n") != std::string::npos) return {};
    return {std::move(name), mapHash(map), hostId(gui)};
}
std::wstring MapPathId(const std::string& path)
{
    // Stable filename discriminator, not a substitute for checking the full path.
    uint64_t pathId = 14695981039346656037ULL;
    for (unsigned char c : path) pathId = (pathId ^ c) * 1099511628211ULL;
    return std::to_wstring(pathId);
}
std::filesystem::path PositionPath(const MapKey& key)
{
    if (key.path.empty()) return {};
    auto file = L"positions-v2-" + std::to_wstring(key.revision) + L"-" +
                std::to_wstring(key.host) + L"-" + MapPathId(key.path) + L".txt";
    return ConfigPath(file.c_str());
}
std::filesystem::path FormationPath(const MapKey& key)
{
    if (key.path.empty()) return {};
    const auto file = L"formation-v2-" + std::to_wstring(key.revision) + L"-" + MapPathId(key.path) + L".txt";
    return ConfigPath(file.c_str());
}
constexpr const char* kFormationHeader = "JSOTF map formation 2";

bool SaveFormation()
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << kFormationHeader << '\n' << std::quoted(formationKey.path) << ' ' << formationKey.revision << '\n';
    for (const auto id : rememberedSquads) out << id << '\n';
    return WriteConfig(FormationPath(formationKey), out.str());
}

void LoadFormation(const MapKey& key, const std::vector<Position>& oldPositions)
{
    formationKey = key;
    rememberedSquads.clear();
    const auto file = FormationPath(key);
    if (file.empty()) return;
    std::error_code ec;
    if (std::filesystem::exists(file, ec) || ec) {
        std::ifstream in(file, std::ios::binary);
        std::array<char, 4096> data{}; // Quoted map path and at most 32 IDs.
        in.read(data.data(), data.size());
        if (in.eof() && !in.bad()) {
            std::istringstream stream(std::string(data.data(), static_cast<size_t>(in.gcount())));
            stream.imbue(std::locale::classic());
            MapKey stored;
            std::string header, mapLine;
            if (std::getline(stream, header) && header == kFormationHeader && std::getline(stream, mapLine)) {
                std::istringstream meta(mapLine);
                meta.imbue(std::locale::classic());
                if ((meta >> std::quoted(stored.path) >> stored.revision) && stored.SameMap(key) &&
                    (meta >> std::ws).eof()) {
                    std::string ids((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
                    if (DecodeSquadIds(ids, rememberedSquads)) return; // An explicit empty profile is authoritative.
                }
            }
        }
        api->Log("JSOTF: ignored unreadable or invalid formation [%s]", key.path.c_str());
        return;
    }
    // Old formation.txt has no map identity and cannot be safely inherited.
    // Only infer squad membership from soldiers actually placed on this map.
    for (const auto& p : oldPositions) {
        if (rememberedSquads.size() == kMaxFormationTeams) break;
        if (p.squad != key.host && std::find(rememberedSquads.begin(), rememberedSquads.end(), p.squad) == rememberedSquads.end())
            rememberedSquads.push_back(p.squad);
    }
    if (!rememberedSquads.empty() && !SaveFormation())
        api->Log("JSOTF: could not migrate saved formation [%s]", key.path.c_str());
}

void RememberSquad(uint32_t id)
{
    if (!id || std::find(rememberedSquads.begin(), rememberedSquads.end(), id) != rememberedSquads.end()) return;
    if (rememberedSquads.size() >= kMaxFormationTeams) {
        api->Log("JSOTF: saved formation is full; squad %u is available in this mission only", id);
        return;
    }
    rememberedSquads.push_back(id);
    if (!SaveFormation()) api->Log("JSOTF: could not save formation to disk; kept for this mission");
}

void ResetFormationProfile()
{
    formationKey = {};
    rememberedSquads.clear();
    restorePending = true;
}
bool ValidPoint(WorldPoint p)
{
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
bool ValidIdentity(const std::string& s)
{
    return !s.empty() && s.size() <= 96 && s.find_first_of("\r\n") == std::string::npos;
}
std::optional<std::vector<Position>> ReadPositionFile(const std::filesystem::path& file, const MapKey& key, bool legacy)
{
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() <= 0 || in.tellg() > static_cast<std::streamoff>(kPlacementFileLimit)) return std::nullopt;
    std::string data(static_cast<size_t>(in.tellg()), '\0');
    in.seekg(0);
    if (!in.read(data.data(), static_cast<std::streamsize>(data.size()))) return std::nullopt;
    std::istringstream parser(data);
    parser.imbue(std::locale::classic());
    std::string header;
    MapKey found;
    uint32_t ignoredSeed = 0;
    if (!std::getline(parser, header) || header != (legacy ? "Coalition Forge positions 1" : "JSOTF positions 2") ||
        !(parser >> std::quoted(found.path) >> found.revision) ||
        (legacy && !(parser >> ignoredSeed)) || !(parser >> found.host) || !(found == key)) return std::nullopt;
    std::vector<Position> result;
    while (parser >> std::ws && parser.peek() != std::char_traits<char>::eof()) {
        Position p;
        if (result.size() >= kPositionLimit ||
            !(parser >> p.squad >> std::quoted(p.name) >> std::quoted(p.role) >> p.point.x >> p.point.y >> p.point.z) ||
            !p.squad || !ValidIdentity(p.name) || !ValidIdentity(p.role) || !ValidPoint(p.point)) return std::nullopt;
        if (std::any_of(result.begin(), result.end(), [&](const Position& other) { return p.SameMember(other); })) return std::nullopt;
        result.push_back(std::move(p));
    }
    return result;
}
std::vector<Position> ReadPositions(const MapKey& key, bool* migrated = nullptr)
{
    if (migrated) *migrated = false;
    const auto file = PositionPath(key);
    if (file.empty()) return {};
    std::error_code ec;
    if (std::filesystem::exists(file, ec) || ec) {
        // Even an empty v2 snapshot is authoritative: don't revive old placements.
        return ReadPositionFile(file, key, false).value_or(std::vector<Position>{});
    }
    const auto prefix = L"positions-" + std::to_wstring(key.revision) + L"-";
    const auto suffix = L"-" + std::to_wstring(key.host) + L".txt";
    std::optional<std::vector<Position>> latest;
    std::filesystem::file_time_type latestTime{};
    std::wstring latestName;
    for (auto it = std::filesystem::directory_iterator(file.parent_path(), ec);
         !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
        const auto name = it->path().filename().wstring();
        if (name.size() <= prefix.size() + suffix.size() || name.compare(0, prefix.size(), prefix) ||
            name.compare(name.size() - suffix.size(), suffix.size(), suffix) ||
            name.find_first_not_of(L"0123456789", prefix.size()) != name.size() - suffix.size()) continue;
        std::error_code entryError;
        if (!it->is_regular_file(entryError) || entryError) continue;
        const auto updated = it->last_write_time(entryError);
        if (entryError || (latest && (updated < latestTime || (updated == latestTime && name <= latestName)))) continue;
        auto parsed = ReadPositionFile(it->path(), key, true);
        if (!parsed) continue;
        latest = std::move(parsed);
        latestTime = updated;
        latestName = name;
    }
    if (!latest || ec) return {};
    if (migrated) *migrated = true;
    return std::move(*latest);
}
bool FlushPositions()
{
    if (!positionsDirty) return true;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "JSOTF positions 2\n" << std::quoted(placementKey.path) << ' ' << placementKey.revision
        << ' ' << placementKey.host << '\n' << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (const auto& p : savedPositions)
        out << p.squad << ' ' << std::quoted(p.name) << ' ' << std::quoted(p.role) << ' '
            << p.point.x << ' ' << p.point.y << ' ' << p.point.z << '\n';
    if (!WriteConfig(PositionPath(placementKey), out.str())) {
        api->Log("JSOTF: could not save deployment positions");
        return false;
    }
    positionsDirty = false;
    return true;
}
int TeamForSlot(void* slot)
{
    if (!slot || isMap(slot)) return -1;
    for (int i = 0; i < formationCount; ++i)
        if (IsUnder(slotUI(slot), formation[i].view)) return i;
    return -1;
}
bool HasLiveSlot(const View& slots, void* slot)
{
    return slot && slots.count > 0 && std::find(slots.items, slots.items + slots.count, slot) != slots.items + slots.count;
}
bool TrooperBelongsToSquad(uint32_t id, const void* person)
{
    if (!person) return false;
    void* squad = FindSquad(id);
    const int count = Count(squad);
    for (int j = 0; j < count; ++j)
        if (person == &roster(squad) + j * trooperSize.Get()) return true;
    return false;
}

bool IsAddedTrooper(void* gui, const void* person)
{
    // The dragged card can be reparented. Use its verified roster pointer,
    // not the name of a soldier or the card's current GUI ancestors.
    if (!person || ownerGUI != gui) return false;
    for (int i = 0; i < formationCount; ++i)
        if (formation[i].id != hostId(gui) && TrooperBelongsToSquad(formation[i].id, person)) return true;
    return false;
}

bool InGuestSoloPlacement(void* gui)
{
    return gui && gui == ownerGUI && formationCount > 0 && InSoloPlacementView(gui);
}

int BeforeDeploymentRefresh(DK2ML_Regs* regs, void*)
{
    regs->scratch[0] = dk2ml::Arg<uintptr_t>(regs, 0);
    return DK2ML_CALL_ORIGINAL;
}
void AfterDeploymentRefresh(DK2ML_Regs* regs, void*)
{
    auto* gui = reinterpret_cast<void*>(regs->scratch[0]);
    if (!InGuestSoloPlacement(gui)) return;
    const auto slots = Slots(gui);
    for (int i = 0; i < slots.count; ++i) {
        void* slot = slots.items[i];
        if (!slot || isMap(slot)) continue;
        void* person = slotTrooper(slot);
        if (person && (&personStats(person))[fatigueStat.Get()] > 0 && IsAddedTrooper(gui, person))
            HideFatigueBadge(slotUI(slot));
    }
}

std::string RosterDisplayName(uint32_t id, bool original);

std::optional<uint32_t> HoveredMapSquad(void* gui, const void* person)
{
    if (!person) return std::nullopt;
    const auto slots = Slots(gui);
    for (int i = 0; i < slots.count; ++i) {
        void* mapSlot = slots.items[i];
        if (!mapSlot || !isMap(mapSlot) || !link(mapSlot)) continue;
        void* card = link(mapSlot);
        if (!HasLiveSlot(slots, card) || isMap(card) || link(card) != mapSlot) continue;
        void* entity = getMapSlotEntity(*gameClient, mapSlotEntityId(&mapSlotInfo(mapSlot)));
        if (!entity || deployedEntityTrooper(entity) != person || !ownsMapSlot(mapSlot)) continue;
        // The hovered map entity owns a native clone. Attribute it through its live
        // reciprocal roster link, never by matching names or the selected banner.
        const void* source = slotTrooper(card);
        if (int team = TeamForSlot(card); team >= 0 && ownerGUI == gui && TrooperBelongsToSquad(formation[team].id, source))
            return formation[team].id;
        const auto host = hostId(gui);
        if (TrooperBelongsToSquad(host, source)) return host;
        return std::nullopt;
    }
    return std::nullopt;
}

void SetTooltipSquad(void* gui, void* tooltip, std::optional<uint32_t> id)
{
    if (!tooltip) return;
    void* label = api->GuiFind(tooltip, "#cf_hover_squad_line");
    if (!id) { Show(label, false); return; }
    if (!label && ui.hoverSquadTemplate) {
        void* header = api->GuiFind(tooltip, "#NameHeader");
        label = CloneInto(ui.hoverSquadTemplate, header, "#cf_hover_squad_line");
    }
    if (label) {
        auto* text = api->GuiFind(label, "#cf_hover_squad_text");
        if (text) Text(text, "Squad: " + RosterDisplayName(*id, *id == hostId(gui)));
        Show(label, text != nullptr);
    }
}

int BeforeGuestTooltip(DK2ML_Regs* regs, void*)
{
    // Build 116 Deploy_UpdateTooltip passes the native tooltip item and trooper,
    // then health, starting health, fatigue and XP by value. Native tooltip
    // positioning runs after this call and includes the new line in its bounds.
    constexpr int kRosterArg = 5, kFatigueArg = 13;
    void* gui = *gameGui;
    void* item = dk2ml::Arg<void*>(regs, 0);
    if (!gui || !item || item != humanTooltip(gui)) return DK2ML_CALL_ORIGINAL;
    const void* person = regs->stack ? dk2ml::Arg<const void*>(regs, kRosterArg) : nullptr;
    const bool placement = InSoloPlacementView(gui);
    SetTooltipSquad(gui, item, ui.hoverSquadTemplate && placement && mode == Mode::Closed ?
                                HoveredMapSquad(gui, person) : std::nullopt);
    if (placement && ownerGUI == gui && IsAddedTrooper(gui, person))
        dk2ml::SetArg<int32_t>(regs, kFatigueArg, 0);
    return DK2ML_CALL_ORIGINAL;
}

int BeforeGuestDeploy(DK2ML_Regs* regs, void*)
{
    regs->scratch[0] = 0;
    void* gui = *gameGui;
    if (!InGuestSoloPlacement(gui)) return DK2ML_CALL_ORIGINAL;
    const auto slots = Slots(gui);
    void* destination = dk2ml::Arg<void*>(regs, 0);
    void* card = dk2ml::Arg<void*>(regs, 1);
    if (!HasLiveSlot(slots, destination) || !isMap(destination) || !ownsMapSlot(destination) ||
        !HasLiveSlot(slots, card) || isMap(card)) return DK2ML_CALL_ORIGINAL;
    void* original = slotTrooper(card);
    if (!IsAddedTrooper(gui, original) || (&personStats(original))[fatigueStat.Get()] <= 0)
        return DK2ML_CALL_ORIGINAL;

    // Stock Deploy_Init clears campaign fatigue for the first squad. Appended
    // cards do not run Deploy_Init. Deploy synchronously reads this source,
    // serializes it and retains its own clone, not this temporary input.
    void* temporary = cloneTrooper(original);
    if (!temporary || temporary == original) return DK2ML_CALL_ORIGINAL;
    (&personStats(temporary))[fatigueStat.Get()] = 0; // Do not alter health, KIA or permanent roster data.
    regs->scratch[0] = reinterpret_cast<uintptr_t>(card);
    regs->scratch[1] = reinterpret_cast<uintptr_t>(original);
    regs->scratch[2] = reinterpret_cast<uintptr_t>(temporary);
    slotTrooper(card) = temporary;
    return DK2ML_CALL_ORIGINAL;
}

void AfterGuestDeploy(DK2ML_Regs* regs, void*)
{
    void* card = reinterpret_cast<void*>(regs->scratch[0]);
    if (!card) return;
    void* temporary = reinterpret_cast<void*>(regs->scratch[2]);
    if (slotTrooper(card) == temporary) slotTrooper(card) = reinterpret_cast<void*>(regs->scratch[1]);
    destroyTrooper(temporary);
    freeGameSlot(temporary, trooperSize.Get());
}

std::vector<Position> ObservePositions(void* gui)
{
    const auto slots = Slots(gui);
    std::vector<Position> result;
    for (int i = 0; i < slots.count && result.size() < kPositionLimit; ++i) {
        void* mapSlot = slots.items[i];
        if (!mapSlot || !isMap(mapSlot)) continue;
        void* card = link(mapSlot);
        if (!HasLiveSlot(slots, card) || isMap(card) || link(card) != mapSlot || !slotTrooper(card)) continue;
        const int team = TeamForSlot(card);
        if (team < 0) continue;
        Position p{formation[team].id, Name(slotTrooper(card)), &personClass(slotTrooper(card)),
                   mapSlotOrigin(&mapSlotInfo(mapSlot))};
        if (ValidIdentity(p.name) && ValidIdentity(p.role) && ValidPoint(p.point)) result.push_back(std::move(p));
    }
    return result;
}
void CapturePositions(void* gui, bool retryWrite = false)
{
    if (positionOwner != gui || !gui || slotUI(&selection(gui)) || !(CurrentMapKey(gui) == placementKey)) return;
    auto current = ObservePositions(gui);
    if (current == lastPositions) {
        if (retryWrite) FlushPositions();
        return;
    }
    // On manual changes merge only changed members, so a blocked restoration
    // doesn't erase its previously saved point merely by opening the mission.
    const auto removeMember = [](const Position& member) {
        savedPositions.erase(std::remove_if(savedPositions.begin(), savedPositions.end(),
            [&](const Position& p) { return p.SameMember(member); }), savedPositions.end());
    };
    for (const auto& p : lastPositions)
        if (std::find(current.begin(), current.end(), p) == current.end()) removeMember(p);
    for (const auto& p : current) {
        if (std::find(lastPositions.begin(), lastPositions.end(), p) != lastPositions.end()) continue;
        removeMember(p);
        if (savedPositions.size() < kPositionLimit) savedPositions.push_back(p);
    }
    lastPositions = std::move(current);
    positionsDirty = true;
    FlushPositions();
}
int SupplyCost(void* trooper)
{
    if (!trooper || !*objectLibrary) return -1;
    void* cls = findClass(*objectLibrary, &personClass(trooper));
    return cls ? classSupply(cls) : -1;
}
bool NearPoint(WorldPoint a, WorldPoint b)
{
    float dx = a.x-b.x, dy = a.y-b.y, dz = a.z-b.z;
    return dx*dx + dy*dy + dz*dz <= 0.025f * 0.025f;
}
bool RestoreOne(void* gui, const Position& p)
{
    const int team = FormationIndex(p.squad);
    if (team < 0) return false;
    const auto slots = Slots(gui);
    void* card = nullptr;
    void* destination = nullptr;
    for (int i = 0; i < slots.count; ++i) {
        void* slot = slots.items[i];
        if (!slot) continue;
        if (isMap(slot)) {
            if (!NearPoint(mapSlotOrigin(&mapSlotInfo(slot)), p.point)) continue;
            if (destination) return false; // ambiguous coordinates
            destination = slot;
        } else if (TeamForSlot(slot) == team && slotTrooper(slot) &&
                   p.name == Name(slotTrooper(slot)) && p.role == &personClass(slotTrooper(slot))) {
            if (card) return false;
            card = slot;
        }
    }
    if (!card || link(card) || !destination || !ownsMapSlot(destination)) return false;
    auto* entity = getMapSlotEntity(*gameClient, mapSlotEntityId(&mapSlotInfo(destination)));
    if (!entity) return false;
    void* occupant = link(destination);
    int previousCost = 0;
    if (occupant) {
        // Native auto-deploy can fill the old guest point with an original
        // squad member before the mod runs. Only at this initial restore,
        // and only for this exact map and original squad, may we replace it.
        if (!HasLiveSlot(slots, occupant) || isMap(occupant) || TeamForSlot(occupant) >= 0 ||
            !IsUnder(slotUI(occupant), deployScreen(gui)) || link(occupant) != destination ||
            !deployedEntityTrooper(entity)) return false;
        previousCost = SupplyCost(slotTrooper(occupant));
    } else if (deployedEntityTrooper(entity)) return false; // game-owned, not a roster link
    const int cost = SupplyCost(slotTrooper(card));
    const int limit = listElements(&defaultHumans(gui)); // native drop uses this count * 100
    if (limit <= 0 || limit > 1024 || cost < 0 || previousCost < 0 ||
        static_cast<int64_t>(usedSupply(gui)) - previousCost + cost > 100LL * limit ||
        !allowsTrooper(slotTrooper(card), destination)) return false;
    placeTrooper(destination, card); // native Deploy itself withdraws the previous occupant
    return link(destination) == card && link(card) == destination;
}
void StartPositions(void* gui, MapKey key, std::vector<Position> positions, bool migrated)
{
    placementKey = std::move(key);
    positionOwner = gui;
    savedPositions = std::move(positions);
    int restored = 0, skipped = 0;
    for (const auto& p : savedPositions) {
        if (RestoreOne(gui, p)) ++restored; else ++skipped;
    }
    lastPositions = ObservePositions(gui);
    positionsDirty = migrated;
    if (migrated) FlushPositions(); // Leave old snapshots untouched.
    if (restored || skipped)
        api->Log("JSOTF: restored %d deployment position(s), %d unavailable [%s]%s", restored, skipped,
                 placementKey.path.c_str(), migrated ? " (legacy snapshot)" : "");
}
void ResetPositions()
{
    positionOwner = nullptr;
    placementKey = {};
    savedPositions.clear();
    lastPositions.clear();
    positionsDirty = false;
}

bool RemoveFormationSquad(void* gui, int index)
{
    if (!gui || ownerGUI != gui || index < 0 || index >= formationCount ||
        !*guiManager || slotUI(&selection(gui))) return false;
    const FormationTeam removed = formation[index];
    const auto slots = Slots(gui);
    std::vector<void*> cards;
    for (int i = 0; i < slots.count; ++i) {
        void* card = slots.items[i];
        if (TeamForSlot(card) != index) continue;
        if (void* mapSlot = link(card)) {
            if (!HasLiveSlot(slots, mapSlot) || !isMap(mapSlot) || link(mapSlot) != card || !ownsMapSlot(mapSlot))
                return false;
        }
        cards.push_back(card);
    }
    if (cards.empty()) return false;
    for (void* card : cards) if (void* mapSlot = link(card)) withdrawTrooper(mapSlot);
    for (void* card : cards) if (link(card)) return false;
    int kept = 0;
    for (int i = 0; i < slots.count; ++i) {
        void* slot = slots.items[i];
        if (std::find(cards.begin(), cards.end(), slot) == cards.end()) slots.items[kept++] = slot;
    }
    std::memcpy(&deploySlots(gui) + offsetof(PointerList, count), &kept, sizeof(kept));
    for (void* card : cards) {
        deleteItem(*guiManager, slotUI(card));
        freeGameSlot(card, slotSize.Get());
    }
    deleteItem(*guiManager, removed.view);
    for (int i = index; i + 1 < formationCount; ++i) formation[i] = formation[i+1];
    formation[--formationCount] = {};
    if (activeTeam == index) activeTeam = -1;
    else if (activeTeam > index) --activeTeam;
    if (rememberedSquads.erase(std::remove(rememberedSquads.begin(), rememberedSquads.end(), removed.id),
                               rememberedSquads.end()) != rememberedSquads.end() && !SaveFormation())
        api->Log("JSOTF: squad removed for this session but writing formation failed");
    if (positionOwner == gui) {
        const auto forSquad = [&](const Position& p) { return p.squad == removed.id; };
        const auto before = savedPositions.size();
        savedPositions.erase(std::remove_if(savedPositions.begin(), savedPositions.end(), forSquad), savedPositions.end());
        lastPositions.erase(std::remove_if(lastPositions.begin(), lastPositions.end(), forSquad), lastPositions.end());
        positionsDirty = positionsDirty || (savedPositions.size() != before);
        FlushPositions();
    }
    api->Log("JSOTF: removed added squad %u (%zu slots)", removed.id, cards.size());
    return true;
}

void RestoreRememberedSquads(void* gui)
{
    // Wait for the native mission UI and roster; never restore into results,
    // the main menu, campaign/co-op/replay, or while a portrait is being dragged.
    if (!restorePending || mode != Mode::Closed || !*guiManager || !InSoloDeploy(gui) ||
        api->GetGameState() != runningState.Get() || !Visible(ui.deploymentHud) ||
        slotUI(&selection(gui)) || !FindSquad(hostId(gui)) ||
        !api->GuiFind(deployScreen(gui), "#unit_header")) return;
    auto key = CurrentMapKey(gui);
    if (key.path.empty()) return;
    bool migrated = false;
    auto positions = ReadPositions(key, &migrated);
    LoadFormation(key, positions);
    restorePending = false;
    int restored = 0, unavailable = 0;
    for (const auto id : rememberedSquads) {
        if (id == hostId(gui) || FormationIndex(id) >= 0) continue;
        void* squad = FindSquad(id);
        if (squad && AddFormationTeam(gui, squad) >= 0) ++restored;
        else ++unavailable;
    }
    StartPositions(gui, std::move(key), std::move(positions), migrated);
    pickMessage = kPickHint;
    if (!rememberedSquads.empty())
        api->Log("JSOTF: restored %d saved squad(s), %d unavailable [%s]", restored, unavailable, formationKey.path.c_str());
}

// Synchronous redirect: the real game builders see mod-owned clones; the
// game's original screen pointers, options and roster are never swapped.
enum class PreviewCall { None, List, Details };
struct PreviewTarget { PreviewCall call; void* receiver; uint32_t hash; };
PreviewTarget preview{};
struct ScopedPreview {
    ScopedPreview(PreviewCall call, void* receiver = nullptr, uint32_t hash = 0)
        : saved(preview) { preview = {call, receiver, hash}; }
    ~ScopedPreview() { preview = saved; }
    PreviewTarget saved;
};

int GetPreviewList(DK2ML_Regs* regs, void*)
{
    if (preview.call != PreviewCall::List || !ui.nativeList) return DK2ML_CALL_ORIGINAL;
    DK2ML_SetResult(regs, reinterpret_cast<uintptr_t>(ui.nativeList));
    return DK2ML_SKIP_ORIGINAL;
}
int GetPreviewDetails(DK2ML_Regs* regs, void*)
{
    if (preview.call != PreviewCall::Details || !ui.nativeDetails ||
        dk2ml::Arg<void*>(regs, 0) != preview.receiver) return DK2ML_CALL_ORIGINAL;
    const void* name = dk2ml::Arg<const void*>(regs, 1);
    if (!name || nameHash(name) != preview.hash) return DK2ML_CALL_ORIGINAL;
    DK2ML_SetResult(regs, reinterpret_cast<uintptr_t>(ui.nativeDetails));
    return DK2ML_SKIP_ORIGINAL;
}

void SuppressStockListActions()
{
    // Native list population can re-show move/delete buttons. The preview
    // uses only the scrollable squad cards, not squad manager mutations.
    for (const char* name : {"#squads_new_but", "#squads_delete_but", "#squads_move_up",
                             "#squads_move_down", "#squads_move_mode"})
        Show(api->GuiFind(ui.nativeList, name), false);
}

bool BuildPreviewParts(void* gui)
{
    if (ui.nativeList && ui.nativeDetails) return true;
    if (!*guiManager || stockScreen(gui) != ui.menus[2] || !ui.stockList || !ui.stockDetails) return false;
    auto make = [](void* source, void* parent, const char* name) {
        void* copy = cloneItem(source);
        if (!copy) return static_cast<void*>(nullptr);
        nameItem(copy, name);
        if (api->GuiAddChild(parent, copy) == DK2ML_OK) return copy;
        // Unattached clones are not registered; the manager handles disposal.
        deleteItem(*guiManager, copy);
        return static_cast<void*>(nullptr);
    };
    ui.nativeList = make(ui.stockList, ui.listPort, "#cf_native_list");
    ui.nativeDetails = make(ui.stockDetails, ui.detailPort, "#cf_native_details");
    const auto has = [](void* parent, std::initializer_list<const char*> names) {
        if (!parent) return false;
        for (auto* name : names) if (!api->GuiFind(parent, name)) return false;
        return true;
    };
    if (!has(ui.nativeList, {"#squad_item_template", "#squads_list_parent"}) ||
        !has(ui.nativeDetails, {"#squad_name", "#unit_status", "#unit_description", "#squad_level", "#squad_progress",
            "#squad_progress_bar", "#squad_medals_list", "#squad_medal_template", "#available_doctrinepoints",
            "#battlehonors_available", "#squad_stats", "totalCampaignsPlayed", "totalMissionsWon", "missionFailed",
            "kills", "rescues", "arrests", "deaths", "doorsKicked"})) {
        if (ui.nativeList) deleteItem(*guiManager, ui.nativeList);
        if (ui.nativeDetails) deleteItem(*guiManager, ui.nativeDetails);
        ui.nativeList = ui.nativeDetails = nullptr;
        return false;
    }
    acceptInput(api->GuiFind(ui.nativeDetails, "#squad_name")) = false;
    SuppressStockListActions();
    api->Log("JSOTF UI: native squad list and details cloned");
    return true;
}

bool PaintPreviewDetails(void* gui, void* squad)
{
    if (!squad || !ui.stockDetails || !ui.nativeDetails || stockScreen(gui) != ui.menus[2]) return false;
    const void* name = &itemName(ui.stockDetails);
    ScopedPreview scope(PreviewCall::Details, stockScreen(gui), nameHash(name));
    // Fail closed if the exact lookup isn't routed on this build.
    if (findHashed(stockScreen(gui), name) != ui.nativeDetails) return false;
    fillDetails(gui, squad);
    return true;
}

void PreviewStatus(void* gui)
{
    void* squad = FindSquad(selectedSquadId);
    const bool current = squad && squadId(squad) == hostId(gui);
    const bool present = squad && FormationIndex(squadId(squad)) >= 0;
    Text(ui.pickStatus, pickMessage != kPickHint ? pickMessage : current || present ? "This squad is already in the joint force." :
         Count(squad) ? kPickHint : "This squad has no eligible members.");
    Show(ui.join, Count(squad) && !current && !present);
    Show(ui.forget, !rememberedSquads.empty());
}

void RelinkPickerRows()
{
    // The stock list builder resolves each cloned card's actions before it
    // attaches the card to its list. In this window that can bind the wheel
    // and ScrollListHere to the hidden stock screen. Resolve again only for
    // the now-parented cards in our clone, keeping native input behavior.
    // Run after the picker is visible: removing a squad can cause the GUI
    // manager to rebuild pointer references during hidden -> shown.
    void* list = api->GuiFind(ui.nativeList, "#squads_list_parent");
    if (!list || !Visible(ui.picker) || !Visible(ui.nativeList)) return;
    for (void* row : Children(list)) {
        if (api->GuiParent(row) == list && api->GuiFind(row, "#squad_id"))
            relinkSquadCard(row, row, ui.nativeList);
    }
}

void ShowPicker(bool show)
{
    Show(ui.picker, show);
    Show(ui.nativeList, show);
    Show(ui.nativeDetails, show);
    if (show) RelinkPickerRows();
}

bool OpenPicker(void* gui)
{
    const auto choices = ReadView(squadList, 512);
    void* initial = FindSquad(activeTeam < 0 ? hostId(gui) : formation[activeTeam].id);
    if (!initial && choices.count) initial = choices.items[0];
    if (!initial || !BuildPreviewParts(gui)) {
        api->Log("JSOTF UI: stock squad controls unavailable");
        return false;
    }
    {
        ScopedPreview scope(PreviewCall::List);
        if (getListPanel() != ui.nativeList) {
            api->Log("JSOTF UI: list redirect not active");
            return false;
        }
        fillList(gui, initial);
    }
    RelinkPickerRows();
    SuppressStockListActions();
    if (!PaintPreviewDetails(gui, initial)) return false;
    selectedSquadId = squadId(initial);
    detailsDirty = false;
    pickMessage = kPickHint;
    mode = Mode::Pick;
    api->GuiSetOrigin(ui.picker, panelOrigin.x, panelOrigin.y);
    ShowPicker(true);
    PreviewStatus(gui);
    return true;
}

int BeforeGuiEvent(DK2ML_Regs* regs, void*)
{
    void* gui = dk2ml::Arg<void*>(regs, 0);
    const auto id = dk2ml::Arg<unsigned>(regs, 1);
    if (!gui || gui != *gameGui || !bound) return DK2ML_CALL_ORIGINAL;
    if (id == playPauseEvent.Get()) {
        // The native Play action immediately hides deployment and can clear links.
        // The same event during gameplay is just pause/resume: don't capture then.
        if (Visible(ui.deploymentHud) && api->GetGameState() == runningState.Get() && InSoloDeploy(gui))
            CapturePositions(gui, true);
        return DK2ML_CALL_ORIGINAL;
    }
    const auto* params = dk2ml::Arg<const void*>(regs, 2);
    if (!params) return DK2ML_CALL_ORIGINAL;
    if (id == editNameEvent.Get() && IsUnder(eventOwner(params), ui.nativeDetails)) return DK2ML_SKIP_ORIGINAL;
    if (id != selectEvent.Get() || !IsUnder(eventOwner(params), ui.nativeList)) return DK2ML_CALL_ORIGINAL;
    // This event from the stock screen normally calls Deploy_Init. For the
    // clone it only changes preview; the regular stock path is untouched.
    if (mode == Mode::Pick && InSoloDeploy(gui) && !slotUI(&selection(gui))) {
        void* source = eventOwner(params);
        if (api->GuiFind(source, "#squad_id") || api->GuiFind(api->GuiParent(source), "#squad_id")) {
            uint32_t id = readSelection(gui, source);
            if (FindSquad(id)) {
                selectedSquadId = id;
                detailsDirty = true;
                pickMessage = kPickHint;
            }
        }
    }
    return DK2ML_SKIP_ORIGINAL;
}

Point ConstrainOrigin(Point desired, int width, int height)
{
    // Keep the title bar and close button recoverable. The user may move
    // part of the tall stock content offscreen to uncover the map.
    const float x = std::max(0.0f, width * 0.5f - 600.0f);
    const float yMax = std::max(0.0f, height * 0.5f - 724.0f);
    const float yMin = -std::clamp(height * 0.5f - 395.0f, 0.0f, 206.0f);
    return {std::clamp(desired.x, -x, x), std::clamp(desired.y, yMin, yMax)};
}
void BeginDrag(void*, float, float, void*)
{
    void* manager = *guiManager;
    if (mode != Mode::Pick || !manager || !InSoloDeploy(*gameGui) || !api->IsGameFocused()) return;
    const Point cursor = guiCursor(manager);
    dragOffset = {cursor.x - panelOrigin.x, cursor.y - panelOrigin.y};
    dragging = true;
}
void UpdateDrag(bool buttonDown)
{
    if (!dragging) return;
    void* manager = *guiManager;
    if (!buttonDown || !manager || !api->IsGameFocused() || mode != Mode::Pick) {
        dragging = false;
        return;
    }
    const Point cursor = guiCursor(manager);
    Point pos = ConstrainOrigin({cursor.x - dragOffset.x, cursor.y - dragOffset.y},
                                guiWidth(manager), guiHeight(manager));
    if (pos.x == panelOrigin.x && pos.y == panelOrigin.y) return;
    if (api->GuiSetOrigin(ui.picker, pos.x, pos.y) == DK2ML_OK) panelOrigin = pos;
}

void RestoreStockBanner()
{
    if (ui.suppressedBanner) Show(ui.suppressedBanner, true);
    ui.suppressedBanner = nullptr;
}

void ShowFormation(void* gui, bool enabled)
{
    const bool cycle = enabled && formationCount > 0 && ownerGUI == gui && ui.stockBanner;
    const bool added = cycle && activeTeam >= 0;
    if (added && ui.suppressedBanner != ui.stockBanner) {
        RestoreStockBanner();
        if (api->GuiIsShown(ui.stockBanner)) ui.suppressedBanner = ui.stockBanner;
    }
    if (added) Show(ui.stockBanner, false); else RestoreStockBanner();
    for (int i = 0; i < formationCount; ++i) Show(formation[i].view, added && i == activeTeam);
    Show(ui.prev, cycle && mode == Mode::Closed);
    Show(ui.next, cycle && mode == Mode::Closed);
    Show(ui.removeSquad, added && mode == Mode::Closed && Visible(ui.deploymentHud));
}

int RosterPageCount() { return (formationCount + kRosterPageSize) / kRosterPageSize; }
int RosterEntry(int row) { return rosterPage * kRosterPageSize + row; }

std::string RosterDisplayName(uint32_t id, bool original)
{
    if (void* squad = FindSquad(id)) {
        const char* name = &squadName(squad);
        size_t n = 0;
        while (n < 32 && name[n]) ++n; // Roster::Squad::name is a StaticString<32>.
        if (n && n < 32) return {name, n};
    }
    return original ? "Original Squad" : "Squad " + std::to_string(id);
}

void RefreshRosterPanel(void* gui)
{
    if (mode != Mode::Roster) { Show(ui.rosterPanel, false); return; }
    const int pages = RosterPageCount();
    rosterPage = std::clamp(rosterPage, 0, pages - 1);
    for (int i = 0; i < kRosterPageSize; ++i) {
        const auto& row = ui.rosterRows[i];
        const int entry = RosterEntry(i); // 0 = original; no removal callback for that row.
        const bool available = entry <= formationCount;
        Show(row.root, available);
        Show(row.remove, available && entry != 0);
        Show(row.original, available && entry == 0);
        Show(row.active, available && entry == activeTeam + 1);
        if (available) Text(row.label, RosterDisplayName(entry ? formation[entry-1].id : hostId(gui), entry == 0));
    }
    Show(ui.rosterPrev, rosterPage > 0);
    Show(ui.rosterNext, rosterPage + 1 < pages);
    Text(ui.rosterPageText, !formationCount ? "No added squads" :
         pages > 1 ? std::to_string(rosterPage+1) + " / " + std::to_string(pages) : "Select a squad to view its roster");
    Show(ui.rosterPanel, true);
}

void LayoutRosterPanel(void* manager)
{
    if (mode != Mode::Roster) return;
    const int width = guiWidth(manager), height = guiHeight(manager);
    if (!Visible(ui.rosterButton) || width < kRosterPanelWidth + 32 || height < kRosterPanelHeight + 32) {
        mode = Mode::Closed;
        Show(ui.rosterPanel, false);
        return;
    }
    const auto anchor = screenOrigin(ui.rosterButton);
    const float x = (width - kRosterPanelWidth) * 0.5f - 16;
    const float y = (height - kRosterPanelHeight) * 0.5f - 16;
    const float below = anchor.y - kRosterPanelHeight * 0.5f - 30;
    const float above = anchor.y + kRosterPanelHeight * 0.5f + 30;
    Place(ui.rosterPanel, {std::clamp(anchor.x, -x, x), std::clamp(below >= -y ? below : above, -y, y)});
}

struct ActionRow { Point add, joined; bool fits; };
ActionRow PositionActionRow(Point status, float statusLeft, int width, int height)
{
    if (width <= 0 || height < 52) return {};
    constexpr float kButtonW = 172, kGap = 12, kPadding = 16;
    const float y = std::clamp(status.y + 1, -height * 0.5f + 24, height * 0.5f - 28);
    const float right = std::min(statusLeft - kPadding, width * 0.5f - kPadding);
    const float first = right - kButtonW - kGap - kButtonW * 0.5f;
    return {{first, y}, {right - kButtonW * 0.5f, y},
            first - kButtonW * 0.5f >= -width * 0.5f + 100};
}

void LayoutTopControls(void* gui, void* manager)
{
    void* original = deployScreen(gui);
    ui.stockBanner = api->GuiFind(original, "#unit_header");
    if (ui.stockBanner) {
        const Point center = screenOrigin(ui.stockBanner);
        const auto size = itemSize(ui.stockBanner);
        // Within the two edges of the flag: above the native squad-switch icon,
        // below the rank, and away from the unit/name rows.
        Place(ui.prev, {center.x - size.x * 0.5f + 24, center.y + 19});
        Place(ui.next, {center.x + size.x * 0.5f - 24, center.y + 19});
        Place(ui.removeSquad, {center.x + size.x * 0.5f - 26, center.y - size.y * 0.5f + 24});
    }
    if (ownerGUI == gui) for (int i = 0; i < formationCount; ++i) {
        void* view = formation[i].view;
        itemSize(view) = itemSize(original);
        Place(view, screenOrigin(original));
    }
    if (!ui.status) ui.status = api->GuiFind(nullptr, "#deploy_troops_info");
    if (!Visible(ui.status)) { Show(ui.plus, false); Show(ui.rosterButton, false); return; }
    const Point anchor = screenOrigin(ui.status);
    float left = anchor.x - 212.0f; // reserve space for the native localized label
    // Count *all* dots, not just visible ones, so the buttons never creep
    // toward the indicator as the mission's size or selection changes.
    for (void* dot : Children(api->GuiFind(ui.status, "#slots_parent")))
        left = std::min(left, screenOrigin(dot).x - itemSize(dot).x * 0.5f);
    const auto row = PositionActionRow(anchor, left, guiWidth(manager), guiHeight(manager));
    if (row.fits) { Place(ui.plus, row.add); Place(ui.rosterButton, row.joined); }
    Show(ui.plus, row.fits);
    Show(ui.rosterButton, row.fits);
}

enum Command { Toggle = 1, Close, JoinSelected, Roster, TeamPrev, TeamNext, ForgetFormation, RemoveSquad,
               CloseRoster, RosterPrev, RosterNext, RosterPickFirst = 100, RosterRemoveFirst = 200 };
void OnClick(void*, float, float, void* value)
{
    void* gui = *gameGui;
    if (!InSoloDeploy(gui) || restorePending || !formationKey.SameMap(CurrentMapKey(gui)) ||
        slotUI(&selection(gui))) return;
    const auto cmd = static_cast<int>(reinterpret_cast<uintptr_t>(value));
    if (cmd == Toggle) {
        if (mode == Mode::Pick) mode = Mode::Closed;
        else if (!OpenPicker(gui)) return;
    } else if (cmd == Close || (cmd == CloseRoster && mode == Mode::Roster)) {
        mode = Mode::Closed;
    } else if (cmd == Roster && InSoloPlacementView(gui) && *guiManager) {
        if (mode == Mode::Roster) mode = Mode::Closed;
        else { mode = Mode::Roster; rosterPage = (activeTeam + 1) / kRosterPageSize; }
    } else if (mode == Mode::Roster && (cmd == RosterPrev || cmd == RosterNext)) {
        rosterPage += cmd == RosterPrev ? -1 : 1;
    } else if (mode == Mode::Roster && cmd >= RosterPickFirst && cmd < RosterPickFirst + kRosterPageSize) {
        const int entry = RosterEntry(cmd - RosterPickFirst);
        if (entry > formationCount || !InSoloPlacementView(gui)) return;
        activeTeam = entry - 1;
        mode = Mode::Closed;
    } else if (mode == Mode::Roster && cmd >= RosterRemoveFirst && cmd < RosterRemoveFirst + kRosterPageSize) {
        const int entry = RosterEntry(cmd - RosterRemoveFirst);
        if (!entry || entry > formationCount || !InSoloPlacementView(gui) || !RemoveFormationSquad(gui, entry - 1)) return;
    } else if (cmd == JoinSelected && mode == Mode::Pick) {
        void* squad = FindSquad(selectedSquadId);
        if (!Count(squad) || hostId(gui) == selectedSquadId || FormationIndex(selectedSquadId) >= 0) return;
        const int index = AddFormationTeam(gui, squad);
        if (index < 0) { PreviewStatus(gui); return; }
        RememberSquad(selectedSquadId);
        activeTeam = index;
        mode = Mode::Closed;
    } else if (cmd == ForgetFormation && mode == Mode::Pick && !rememberedSquads.empty()) {
        rememberedSquads.clear();
        if (SaveFormation()) pickMessage = "Saved squads cleared for this map.";
        else {
            pickMessage = "Cleared for this deployment only. Could not save.";
            api->Log("JSOTF: could not clear the map formation file");
        }
        PreviewStatus(gui);
    } else if (cmd == RemoveSquad && mode == Mode::Closed && Visible(ui.deploymentHud) &&
               api->GetGameState() == runningState.Get()) {
        if (!RemoveFormationSquad(gui, activeTeam)) return;
    } else if (mode == Mode::Closed && formationCount && (cmd == TeamPrev || cmd == TeamNext)) {
        const int n = formationCount + 1;
        activeTeam = (activeTeam + 1 + (cmd == TeamPrev ? -1 : 1) + n) % n - 1;
    }
    if (mode != Mode::Pick) { dragging = false; detailsDirty = false; }
    Show(ui.picker, mode == Mode::Pick);
    if (mode == Mode::Pick) RelinkPickerRows();
    RefreshRosterPanel(gui);
    if (void* manager = *guiManager) LayoutRosterPanel(manager);
    ShowFormation(gui, true);
}

bool BindButton(void* item, int cmd)
{
    return item && api->GuiSetCallback(item, static_cast<int>(clickEvent.Get()), OnClick,
        reinterpret_cast<void*>(static_cast<uintptr_t>(cmd))) == DK2ML_OK;
}

bool BindUI()
{
    ui.root = api->GuiFind(nullptr, "#cf_panel");
    if (!ui.root) return false;
    const auto find = [](const char* name) { return api->GuiFind(ui.root, name); };
    ui.picker = find("#cf_picker");
    ui.views = find("#cf_views");
    ui.viewTemplate = find("#cf_view_template");
    ui.prev = find("#cf_team_prev");
    ui.next = find("#cf_team_next");
    ui.removeSquad = find("#cf_remove_squad");
    ui.plus = find("#cf_plus");
    ui.rosterButton = find("#cf_roster");
    ui.rosterPanel = find("#cf_roster_panel");
    ui.rosterPageText = find("#cf_roster_page");
    ui.rosterPrev = find("#cf_roster_page_prev");
    ui.rosterNext = find("#cf_roster_page_next");
    ui.hoverSquadTemplate = find("#cf_hover_squad_template");
    ui.pickStatus = find("#cf_pick_status");
    ui.join = find("#cf_add_team");
    ui.forget = find("#cf_forget");
    ui.deploymentHud = api->GuiFind(nullptr, "#HUD_Deploy");
    ui.listPort = find("#cf_list_port");
    ui.detailPort = find("#cf_detail_port");
    ui.menus = {api->GuiFind(nullptr, "Customization_Screen"), api->GuiFind(nullptr, "Doctrine_Screen"),
                api->GuiFind(nullptr, "Squad_Screen"), api->GuiFind(nullptr, "Menu_Endscreen")};
    ui.stockList = getListPanel();
    ui.stockDetails = ui.menus[2] ? api->GuiFind(ui.menus[2], "#squad_details_panel") : nullptr;
    if (!ui.picker || !ui.views || !ui.viewTemplate || !ui.prev || !ui.next || !ui.plus ||
        !ui.rosterButton || !ui.rosterPanel || !ui.rosterPageText || !ui.pickStatus ||
        !ui.listPort || !ui.detailPort || !ui.stockList || !ui.stockDetails) return false;
    for (int i = 0; i < kRosterPageSize; ++i) {
        const auto name = [i](const char* p) { return std::string(p) + std::to_string(i); };
        auto& row = ui.rosterRows[i];
        row = {find(name("#cf_roster_row_").c_str()), find(name("#cf_roster_select_").c_str()),
               find(name("#cf_roster_name_").c_str()), find(name("#cf_roster_remove_").c_str()),
               find(name("#cf_roster_original_").c_str()), find(name("#cf_roster_active_").c_str())};
        if (!row.root || !row.label || !row.original || !row.active || !BindButton(row.select, RosterPickFirst + i) ||
            !BindButton(row.remove, RosterRemoveFirst + i)) return false;
    }
    const struct { const char* name; int cmd; } buttons[] = {
        {"#cf_plus", Toggle}, {"#cf_roster", Roster}, {"#cf_pick_close", Close}, {"#cf_add_team", JoinSelected},
        {"#cf_team_prev", TeamPrev}, {"#cf_team_next", TeamNext}, {"#cf_forget", ForgetFormation},
        {"#cf_remove_squad", RemoveSquad}, {"#cf_roster_close", CloseRoster},
        {"#cf_roster_page_prev", RosterPrev}, {"#cf_roster_page_next", RosterNext},
    };
    for (auto b : buttons) if (!BindButton(find(b.name), b.cmd)) {
        api->Log("JSOTF UI: missing button %s", b.name);
        return false;
    }
    auto* header = find("#cf_drag");
    if (!header || api->GuiSetCallback(header, static_cast<int>(cursorDown.Get()), BeginDrag, nullptr) != DK2ML_OK)
        return false;
    api->Log("JSOTF UI: movable stock squad selector ready");
    return true;
}

void OnGUI(const DK2ML_Event*, void*)
{
    FlushPositions(); // Only use our saved data; old GUI pointers are invalid here.
    ResetPositions();
    ui = {};
    positionedWidth = positionedHeight = 0;
    mode = Mode::Closed;
    rosterPage = 0;
    formation = {};
    ownerGUI = nullptr;
    formationCount = 0;
    activeTeam = -1;
    ResetFormationProfile();
    detailsDirty = dragging = false;
    bound = BindUI();
    retryBind = !bound;
}
void OnFrame(const DK2ML_Event*, void*)
{
    if (retryBind) { retryBind = false; bound = BindUI(); }
    if (!bound) return;
    auto* gui = *gameGui;
    const bool show = InSoloDeploy(gui);
    if (ui.hoverSquadTemplate && gui && (!show || !Visible(ui.deploymentHud) || mode != Mode::Closed ||
                                      api->GetGameState() != runningState.Get()))
        SetTooltipSquad(gui, humanTooltip(gui), std::nullopt);
    if ((!show && mode != Mode::Closed) || (mode == Mode::Roster && !InSoloPlacementView(gui))) {
        mode = Mode::Closed;
        detailsDirty = dragging = false;
        ShowPicker(false);
        Show(ui.rosterPanel, false);
    }
    Show(ui.root, show);
    if (!show) { ShowFormation(gui, false); return; }
    RestoreRememberedSquads(gui);
    if (Visible(ui.deploymentHud) && api->GetGameState() == runningState.Get()) CapturePositions(gui);
    if (void* manager = *guiManager) {
        const int width = guiWidth(manager), height = guiHeight(manager);
        if (width > 0 && height > 0 && (width != positionedWidth || height != positionedHeight)) {
            positionedWidth = width;
            positionedHeight = height;
            panelOrigin = ConstrainOrigin(panelOrigin, width, height);
            api->GuiSetOrigin(ui.picker, panelOrigin.x, panelOrigin.y);
        }
        LayoutTopControls(gui, manager);
        LayoutRosterPanel(manager);
    }
    ShowFormation(gui, true);
    if (mode == Mode::Pick) {
        if (detailsDirty) {
            detailsDirty = false;
            if (PaintPreviewDetails(gui, FindSquad(selectedSquadId))) PreviewStatus(gui);
            else { mode = Mode::Closed; dragging = false; ShowPicker(false); }
        }
        if (dragging) UpdateDrag((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
    }
}

int BeforeDestroy(DK2ML_Regs* regs, void*)
{
    void* gui = dk2ml::Arg<void*>(regs, 0);
    regs->scratch[0] = gui && gui == (ownerGUI ? ownerGUI : *gameGui);
    if (regs->scratch[0]) {
        // Don't sample here: native teardown may have already cleared some links.
        FlushPositions();
        RestoreStockBanner();
    }
    return DK2ML_CALL_ORIGINAL;
}
void OnDestroy(DK2ML_Regs* regs, void*)
{
    if (!regs->scratch[0]) return;
    // Stock Destroy has already detached and freed the roster and map slots.
    // Only the remaining display trees belong to this plugin.
    if (void* manager = *guiManager) for (int i = 0; i < formationCount; ++i)
        deleteItem(manager, formation[i].view);
    ResetPositions();
    formation = {};
    ownerGUI = nullptr;
    formationCount = 0;
    activeTeam = -1;
    ResetFormationProfile();
    dragging = detailsDirty = false;
    selectedSquadId = 0;
    mode = Mode::Closed;
    rosterPage = 0;
    pickMessage = kPickHint;
    if (bound) { ShowPicker(false); Show(ui.rosterPanel, false); Show(ui.prev, false); Show(ui.next, false); Show(ui.removeSquad, false); Show(ui.root, false); }
}
} // namespace

DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API* loader, const DK2ML_PluginInfo*)
{
    if (!loader || loader->apiVersion < DK2ML_API_VERSION) return 1;
    api = loader;
    const uint32_t version = api->GetGameVersion();
    if (version != 116) { api->Log("JSOTF: game build 116 required, got %u", version); return 2; }
    if (!dk2ml::ResolveAll(api)) return 3;
    squadList = api->ResolveSymbol("Roster::m_squads");
    if (fatigueStat.Get() < 0 || fatigueStat.Get() >= humanStatCount.Get() || humanStatCount.Get() > 256 ||
        personStats.Offset() % alignof(int32_t) != 0 ||
        static_cast<size_t>(personStats.Offset()) + static_cast<size_t>(humanStatCount.Get()) * sizeof(int32_t) >
            static_cast<size_t>(personUpgrades.Offset()) || static_cast<size_t>(personUpgrades.Offset()) >= trooperSize.Get()) {
        api->Log("JSOTF: unsupported trooper stats layout");
        return 4;
    }
    if (!squadList || squadListSize.Get() != sizeof(PointerList) || slotListSize.Get() != sizeof(PointerList) ||
        squadSize.Get() < static_cast<size_t>(roster.Offset()) + trooperSize.Get() * kMaxRoster ||
        slotSize.Get() < static_cast<size_t>(slotTrooper.Offset()) + sizeof(void*) ||
        slotSize.Get() < static_cast<size_t>(slotUI.Offset()) + sizeof(void*) ||
        slotSize.Get() < static_cast<size_t>(link.Offset()) + sizeof(void*) ||
        slotSize.Get() <= static_cast<size_t>(isMap.Offset())) {
        api->Log("JSOTF: unsupported roster/deploy list layout");
        return 4;
    }
    if (!dk2ml::Hook(api, destroy, BeforeDestroy, OnDestroy) ||
        !dk2ml::Hook(api, getListPanel, GetPreviewList) || !dk2ml::Hook(api, findHashed, GetPreviewDetails) ||
        !dk2ml::Hook(api, guiEvent, BeforeGuiEvent) ||
        !dk2ml::Hook(api, placeTrooper, BeforeGuestDeploy, AfterGuestDeploy) ||
        !dk2ml::Hook(api, refreshDeployment, BeforeDeploymentRefresh, AfterDeploymentRefresh) ||
        !dk2ml::Hook(api, updateHumanTooltip, BeforeGuestTooltip) ||
        !dk2ml::On(api, DK2ML_EVENT_GUI_LOADED, OnGUI) || !dk2ml::On(api, DK2ML_EVENT_FRAME, OnFrame)) return 5;
    api->Log("JSOTF 0.8.8 ready; deployed trooper tooltips show their squad");
    return 0;
}
