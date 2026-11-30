#include "ClientShared.h"

#include <LINEARWIN/linearwin.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>

#include "linearui.h"
#include "Auth.h"
#include "ClientMenu.h"
#include "LogoMark.h"
#include "UiScale.h"
#include "UiTheme.h"
#include "WebJson.h"
#include "Vehicle.h"

// The client's chrome is cut from the same grid as the world it floats over:
// square plates, one hairline outline, and at most one accent edge on each
// surface, facing the view. Nothing is rounded and nothing drops a shadow, so
// the only soft thing on screen is the game itself.
//
// Type is one family at one size. The hierarchy comes from ink (text, muted,
// accent) and from space rather than from tracked capitals, which is what the
// words here used to be: a label above every heading in the same voice as the
// heading is a label that says nothing.
void applyModernPlayerStyle() {
    LinearUIStyle& style = LinearUI::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 0.0f;
    style.PopupRounding = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabRounding = 0.0f;
    // The plates outline themselves (see chrome::plate), so a window border on
    // top of that would be a second line in a different colour.
    style.WindowBorderSize = 0.0f;
    style.FrameBorderSize = 1.0f;
    style.WindowPadding = LinearVec2(16.0f, 14.0f);
    style.FramePadding = LinearVec2(10.0f, 6.0f);
    style.ItemSpacing = LinearVec2(10.0f, 8.0f);

    // The palette is the project's own, from UiTheme.h. Only the translucency
    // stays local: these panels float over the world and must let it show
    // through, which the tool windows have no reason to do.
    linear::ui::theme::applyColors(style);
    style.Colors[LinearUICol_WindowBg].w = 0.94f;
    style.Colors[LinearUICol_ChildBg].w = 0.94f;
    style.Colors[LinearUICol_PopupBg].w = 0.97f;
    style.Colors[LinearUICol_Border].w = 0.55f;
}

LinearUIWindowFlags overlayFlags() {
    return LinearUIWindowFlags_NoDecoration |
           LinearUIWindowFlags_NoSavedSettings |
           LinearUIWindowFlags_NoFocusOnAppearing |
           LinearUIWindowFlags_NoNav |
           LinearUIWindowFlags_NoMove;
}

namespace {

LinearU32 packedColor(const LinearVec4& color) {
    const auto channel = [](float value) {
        return static_cast<LinearU32>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return channel(color.x) | (channel(color.y) << 8) | (channel(color.z) << 16) |
           (channel(color.w) << 24);
}

LinearVec4 fadedColor(LinearVec4 color, float alpha) {
    color.w = alpha;
    return color;
}

// The marks in the rail and on a row's buttons are drawn from circles, lines and
// rectangles: a glyph font would be one more file the packaged build carries, and
// this is all that has to read at eighteen pixels.
enum MenuIcon {
    MENU_ICON_PEOPLE,
    MENU_ICON_SETTINGS,
    MENU_ICON_REPORT,
    MENU_ICON_HELP,
    MENU_ICON_SEARCH,
    MENU_ICON_FLAG,
    MENU_ICON_BLOCK,
    MENU_ICON_MENU
};

void drawMenuIcon(LinearDrawList* draw, MenuIcon icon, const LinearVec2& center, float size,
                  LinearU32 color) {
    const float half = size * 0.5f;
    const float stroke = std::max(1.0f, size * 0.09f);
    switch (icon) {
        case MENU_ICON_PEOPLE:
            // One figure in front of another: two heads over two shoulders is all
            // that reads at this size.
            draw->AddCircleFilled(LinearVec2(center.x - half * 0.36f, center.y - half * 0.34f),
                                  size * 0.16f, color, 16);
            draw->AddRectFilled(LinearVec2(center.x - half * 0.74f, center.y + half * 0.02f),
                                LinearVec2(center.x + half * 0.02f, center.y + half * 0.54f), color,
                                size * 0.16f);
            draw->AddCircleFilled(LinearVec2(center.x + half * 0.42f, center.y - half * 0.24f),
                                  size * 0.13f, color, 16);
            draw->AddRectFilled(LinearVec2(center.x + half * 0.12f, center.y + half * 0.14f),
                                LinearVec2(center.x + half * 0.74f, center.y + half * 0.54f), color,
                                size * 0.13f);
            break;
        case MENU_ICON_SETTINGS:
            // A ring with eight teeth: a gear at this size is a ring and a comb.
            draw->AddCircle(center, size * 0.26f, color, 20, stroke);
            for (int tooth = 0; tooth < 8; ++tooth) {
                const float angle = static_cast<float>(tooth) * 3.14159265f / 4.0f;
                draw->AddLine(LinearVec2(center.x + std::cos(angle) * size * 0.30f,
                                       center.y + std::sin(angle) * size * 0.30f),
                              LinearVec2(center.x + std::cos(angle) * size * 0.46f,
                                       center.y + std::sin(angle) * size * 0.46f),
                              color, stroke);
            }
            break;
        case MENU_ICON_REPORT:
            draw->AddLine(LinearVec2(center.x - half * 0.36f, center.y - half * 0.64f),
                          LinearVec2(center.x - half * 0.10f, center.y + half * 0.64f), color,
                          stroke);
            draw->AddTriangleFilled(
                LinearVec2(center.x - half * 0.30f, center.y - half * 0.58f),
                LinearVec2(center.x + half * 0.68f, center.y - half * 0.26f),
                LinearVec2(center.x - half * 0.16f, center.y + half * 0.08f), color);
            break;
        case MENU_ICON_HELP: {
            draw->AddCircle(center, size * 0.40f, color, 22, stroke);
            const LinearVec2 mark = LinearUI::CalcTextSize("?");
            draw->AddText(LinearVec2(center.x - mark.x * 0.5f, center.y - mark.y * 0.5f), color,
                          "?");
            break;
        }
        case MENU_ICON_SEARCH:
            draw->AddCircle(LinearVec2(center.x - size * 0.07f, center.y - size * 0.07f),
                            size * 0.25f, color, 20, stroke);
            draw->AddLine(LinearVec2(center.x + size * 0.12f, center.y + size * 0.12f),
                          LinearVec2(center.x + size * 0.34f, center.y + size * 0.34f), color,
                          std::max(1.0f, stroke * 1.2f));
            break;
        case MENU_ICON_FLAG:
            draw->AddLine(LinearVec2(center.x - size * 0.24f, center.y - size * 0.36f),
                          LinearVec2(center.x - size * 0.24f, center.y + size * 0.36f), color,
                          stroke);
            draw->AddRectFilled(LinearVec2(center.x - size * 0.19f, center.y - size * 0.31f),
                                LinearVec2(center.x + size * 0.31f, center.y + size * 0.01f), color,
                                size * 0.04f);
            break;
        case MENU_ICON_BLOCK:
            draw->AddCircle(center, size * 0.30f, color, 22, std::max(1.0f, stroke * 1.2f));
            draw->AddLine(LinearVec2(center.x - size * 0.20f, center.y + size * 0.20f),
                          LinearVec2(center.x + size * 0.20f, center.y - size * 0.20f), color,
                          std::max(1.0f, stroke * 1.2f));
            break;
        case MENU_ICON_MENU:
            // Three bars, the mark a player already reads as "the menu".
            for (int bar = -1; bar <= 1; ++bar) {
                const float y = center.y + half * 0.44f * static_cast<float>(bar);
                draw->AddLine(LinearVec2(center.x - half * 0.72f, y),
                              LinearVec2(center.x + half * 0.72f, y), color, stroke);
            }
            break;
    }
}

// The pieces every plate is built from. A surface is a square with a hairline
// outline and, at most, one accent edge: that edge is what says which way the
// surface faces, so the client never needs a shadow or a rounded corner to keep
// two panels from reading as one.
namespace chrome {

constexpr float kOutline = 1.0f;
constexpr float kEdge = 3.0f;

enum class Edge { None, Top, Left, Right, Bottom };
enum class Tone { Quiet, Primary, Danger };

LinearVec4 plateFill() { return fadedColor(linear::ui::theme::colors().panel, 0.94f); }

void plate(LinearDrawList* draw, const LinearVec2& min, const LinearVec2& max, Edge edge) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    draw->AddRect(min, max, packedColor(palette.border), 0.0f, 0, kOutline);
    switch (edge) {
        case Edge::Top:
            draw->AddRectFilled(min, LinearVec2(max.x, min.y + kEdge),
                                packedColor(palette.accentStrong));
            break;
        case Edge::Left:
            draw->AddRectFilled(min, LinearVec2(min.x + kEdge, max.y),
                                packedColor(palette.accentStrong));
            break;
        case Edge::Right:
            draw->AddRectFilled(LinearVec2(max.x - kEdge, min.y), max,
                                packedColor(palette.accentStrong));
            break;
        case Edge::Bottom:
            draw->AddRectFilled(LinearVec2(min.x, max.y - kEdge), max,
                                packedColor(palette.accentStrong));
            break;
        case Edge::None:
            break;
    }
}

// The plate of the window currently being drawn, outlined on its outside edge.
void windowPlate(LinearDrawList* draw, Edge edge) {
    const LinearVec2 pos = LinearUI::GetWindowPos();
    const LinearVec2 size = LinearUI::GetWindowSize();
    plate(draw, pos, LinearVec2(pos.x + size.x, pos.y + size.y), edge);
}

void centeredText(LinearDrawList* draw, const LinearVec2& min, const LinearVec2& extent,
                  LinearU32 color, const char* text) {
    const LinearVec2 textSize = LinearUI::CalcTextSize(text);
    draw->AddText(LinearVec2(min.x + (extent.x - textSize.x) * 0.5f,
                             min.y + (extent.y - textSize.y) * 0.5f),
                  color, text);
}

// A button is a plate with a word on it, filled only when it is the page's one
// action: a stack of filled buttons is a stack the eye has to weigh, so every
// other action is outlined and waits to be read.
bool button(const char* label, const LinearVec2& size, Tone tone) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 origin = LinearUI::GetCursorScreenPos();
    const LinearVec2 extent(size.x > 0.0f ? size.x : LinearUI::GetContentRegionAvail().x, size.y);
    LinearUI::PushID(label);
    const bool pressed = LinearUI::InvisibleButton("##plate", extent);
    const bool hovered = LinearUI::IsItemHovered();
    LinearUI::PopID();

    LinearVec4 fill = palette.frame;
    LinearVec4 ink = palette.text;
    LinearVec4 outline = palette.border;
    float thickness = kOutline;
    if (tone == Tone::Primary) {
        fill = palette.accentStrong;
        // Mint takes dark ink; the deep shade the light palette uses takes white.
        ink = linear::ui::theme::isLight() ? palette.panel : palette.background;
        outline = hovered ? ink : palette.accentStrong;
        thickness = hovered ? kOutline * 2.0f : kOutline;
    } else if (tone == Tone::Danger) {
        // The frame carries the warning and the words stay in full ink: the
        // palette's red is a mark, and on the pale one it is not dark enough to
        // spell a label with.
        fill = hovered ? palette.frameHovered : palette.frame;
        ink = palette.text;
        outline = palette.error;
    } else if (hovered) {
        fill = palette.frameHovered;
        outline = palette.muted;
    }

    LinearDrawList* draw = LinearUI::GetWindowDrawList();
    const LinearVec2 maxCorner(origin.x + extent.x, origin.y + extent.y);
    draw->AddRectFilled(origin, maxCorner, packedColor(fill));
    draw->AddRect(origin, maxCorner, packedColor(outline), 0.0f, 0, thickness);
    centeredText(draw, origin, extent, packedColor(ink), label);
    return pressed;
}

// A hotbar slot: a square with its key in the corner, so the number reads as the
// key that picks the slot rather than as the slot's label.
void slot(LinearDrawList* draw, const LinearVec2& min, float size, int index) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 maxCorner(min.x + size, min.y + size);
    draw->AddRectFilled(min, maxCorner, packedColor(palette.frame));
    draw->AddRect(min, maxCorner, packedColor(palette.border), 0.0f, 0, kOutline);
    const std::string number = std::to_string(index);
    draw->AddText(LinearVec2(min.x + 5.0f, min.y + 3.0f), packedColor(palette.muted),
                  number.c_str());
}

// A key printed as the key it is, for a prompt about pressing it.
void keycap(LinearDrawList* draw, const LinearVec2& min, float size, const char* key) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 maxCorner(min.x + size, min.y + size);
    draw->AddRectFilled(min, maxCorner, packedColor(palette.frame));
    draw->AddRect(min, maxCorner, packedColor(palette.muted), 0.0f, 0, kOutline);
    centeredText(draw, min, LinearVec2(size, size), packedColor(palette.text), key);
}

// Health as ten notches rather than a smooth bar with a number inside it: a
// glance answers "how many left" without reading anything, which is what a
// health bar is for and what a labelled progress bar is not.
void notches(LinearDrawList* draw, const LinearVec2& min, float width, float height,
             float fraction, bool low) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const int count = 10;
    const float gap = 3.0f;
    const float notch = std::max(1.0f, (width - gap * static_cast<float>(count - 1)) /
                                          static_cast<float>(count));
    const float filled = std::clamp(fraction, 0.0f, 1.0f) * static_cast<float>(count);
    for (int index = 0; index < count; ++index) {
        const LinearVec2 from(min.x + (notch + gap) * static_cast<float>(index), min.y);
        const LinearVec2 to(from.x + notch, min.y + height);
        draw->AddRectFilled(from, to, packedColor(palette.progressTrack));
        const float covered = std::clamp(filled - static_cast<float>(index), 0.0f, 1.0f);
        if (covered > 0.0f) {
            draw->AddRectFilled(from, LinearVec2(from.x + notch * covered, to.y),
                                packedColor(low ? palette.error : palette.ok));
        }
    }
}

// A player's score as a rail under their name, measured against the best score
// in the session. A bare number column says who is ahead only after you read
// four numbers; a rail says it at a glance, which is the whole point of a score
// a world keeps per player.
void scoreRail(LinearDrawList* draw, const LinearVec2& min, float width, float fraction) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 to(min.x + width, min.y + 2.0f);
    draw->AddRectFilled(min, to, packedColor(palette.border));
    if (fraction > 0.0f) {
        draw->AddRectFilled(min, LinearVec2(min.x + width * std::clamp(fraction, 0.0f, 1.0f),
                                           to.y),
                            packedColor(palette.accentStrong));
    }
}

}  // namespace chrome

// A page in the menu's rail. The open page is marked by the accent bar at the
// rail's edge and by full ink; a hovered one only brightens, so hovering never
// reads as switching pages.
bool railItem(const char* label, EscapeMenuTab tab, MenuIcon icon, float width, float height,
              float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 origin = LinearUI::GetCursorScreenPos();
    LinearUI::PushID(static_cast<int>(tab));
    const bool pressed = LinearUI::InvisibleButton("##page", LinearVec2(width, height));
    const bool hovered = LinearUI::IsItemHovered();
    LinearUI::PopID();

    const bool active = escapeMenuTab == tab;
    const LinearVec4 ink = (active || hovered) ? palette.text : palette.muted;
    LinearDrawList* draw = LinearUI::GetWindowDrawList();
    const LinearVec2 maxCorner(origin.x + width, origin.y + height);
    if (active) {
        draw->AddRectFilled(origin, maxCorner, packedColor(palette.frame));
        draw->AddRectFilled(origin, LinearVec2(origin.x + chrome::kEdge, maxCorner.y),
                            packedColor(palette.accentStrong));
    }
    const float iconSize = UiScale::Px(18.0f, uiScale);
    const float gap = UiScale::Px(10.0f, uiScale);
    const float left = origin.x + UiScale::Px(14.0f, uiScale);
    drawMenuIcon(draw, icon, LinearVec2(left + iconSize * 0.5f, origin.y + height * 0.5f),
                 iconSize, packedColor(ink));
    const LinearVec2 textSize = LinearUI::CalcTextSize(label);
    draw->AddText(LinearVec2(left + iconSize + gap, origin.y + (height - textSize.y) * 0.5f),
                  packedColor(ink), label);
    return pressed;
}

// A small square mark beside a player: open their profile, report them, block
// them. The tooltip is the label, and the item's id, so three of them can sit on
// one row without colliding.
bool menuIconButton(MenuIcon icon, const char* tooltip, float size) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 origin = LinearUI::GetCursorScreenPos();
    LinearUI::PushID(tooltip);
    const bool pressed = LinearUI::InvisibleButton("##mark", LinearVec2(size, size));
    const bool hovered = LinearUI::IsItemHovered();
    LinearUI::SetItemTooltip("%s", tooltip);
    LinearUI::PopID();

    LinearDrawList* draw = LinearUI::GetWindowDrawList();
    const LinearVec2 maxCorner(origin.x + size, origin.y + size);
    draw->AddRectFilled(origin, maxCorner,
                        packedColor(hovered ? palette.frameHovered : palette.frame));
    draw->AddRect(origin, maxCorner, packedColor(hovered ? palette.muted : palette.border),
                  0.0f, 0, chrome::kOutline);
    drawMenuIcon(draw, icon, LinearVec2(origin.x + size * 0.5f, origin.y + size * 0.5f),
                 size * 0.58f, packedColor(hovered ? palette.text : palette.muted));
    return pressed;
}

// A list row cannot be a 3D portrait, so the tile is the figure a player would
// recognise: their head colour over their shirt colour.
void drawMenuAvatar(LinearDrawList* draw, const LinearVec2& origin, float size,
                    const linearmath::vec3& head, const linearmath::vec3& torso) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 maxCorner(origin.x + size, origin.y + size);
    draw->AddRectFilled(origin, maxCorner, packedColor(palette.frame));
    draw->AddRectFilled(LinearVec2(origin.x + size * 0.18f, origin.y + size * 0.52f),
                        LinearVec2(origin.x + size * 0.82f, origin.y + size * 0.98f),
                        packedColor(LinearVec4(torso.x, torso.y, torso.z, 1.0f)));
    draw->AddCircleFilled(LinearVec2(origin.x + size * 0.5f, origin.y + size * 0.36f),
                          size * 0.21f, packedColor(LinearVec4(head.x, head.y, head.z, 1.0f)),
                          18);
    draw->AddRect(origin, maxCorner, packedColor(palette.border), 0.0f, 0, chrome::kOutline);
}

// A name resolved to an account id costs one request, and a session asks about
// the same players again, so each answer is kept until the client exits.
std::map<std::string, int> resolvedUserIds;
std::string menuStatus;
bool menuStatusIsError = false;
int reportTargetKind = 0;  // 1 when the open report is about a player
std::string reportTargetName;
char reportReason[240] = "";
// The name typed on the Report page, kept beside the resolved target because a
// text field needs a buffer and a report needs a name.
char reportTargetInput[32] = "";

void setMenuStatus(const std::string& text, bool isError = false) {
    menuStatus = text;
    menuStatusIsError = isError;
}

// One place that points a report at a target: a row's flag and the Report page's
// own field have to agree on who is being reported, whichever was used last.
void setReportTarget(const std::string& username) {
    reportTargetKind = username.empty() ? 0 : 1;
    reportTargetName = username;
    copyToBuffer(reportTargetInput, sizeof(reportTargetInput), username);
}

// A paragraph of explanation under a control. Muted and wrapped, because it is
// the one voice on these plates that is never the thing to act on.
void note(const char* text) {
    LinearUI::PushStyleColor(LinearUICol_Text, linear::ui::theme::muted());
    LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() + LinearUI::GetContentRegionAvail().x);
    LinearUI::TextWrapped("%s", text);
    LinearUI::PopTextWrapPos();
    LinearUI::PopStyleColor();
}

// A status line: what the last action did, in the colour of its outcome. It is
// the one place the client says "the site did not take that" in words.
void statusLine() {
    if (menuStatus.empty()) {
        return;
    }
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    LinearUI::PushStyleColor(LinearUICol_Text, menuStatusIsError ? palette.error : palette.muted);
    LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() + LinearUI::GetContentRegionAvail().x);
    LinearUI::TextWrapped("%s", menuStatus.c_str());
    LinearUI::PopTextWrapPos();
    LinearUI::PopStyleColor();
}

// The site names every account by id, and the menu only knows the names in this
// session. A refused lookup is reported once, in the menu's own status line,
// rather than silently doing nothing.
int resolveUserId(const std::string& username) {
    const auto known = resolvedUserIds.find(username);
    if (known != resolvedUserIds.end()) {
        return known->second;
    }
    if (std::strlen(authToken) == 0) {
        setMenuStatus("Sign in to look players up on the site.", true);
        return 0;
    }
    const std::string response =
        Auth::httpGet(automaticWebServerUrl() + "/api/users/search?q=" + username, authToken);
    const int userId = linear::client_menu::findUserId(response, username);
    if (userId <= 0) {
        setMenuStatus("The site did not find " + username + ".", true);
        return 0;
    }
    resolvedUserIds[username] = userId;
    return userId;
}

void requestFriend(const std::string& username) {
    const int userId = resolveUserId(username);
    if (userId <= 0) {
        return;
    }
    const std::string body = "{\"userId\":" + std::to_string(userId) + "}";
    const linear::http::Response response = linear::http::request(
        "POST", automaticWebServerUrl() + "/api/friends/request", body, authToken);
    if (!response.ok()) {
        std::string message = Auth::jsonStringField(response.body, "error");
        if (message.empty()) {
            message = "The site did not accept the friend request.";
        }
        setMenuStatus(message, true);
        return;
    }
    setMenuStatus("Friend request sent to " + username + ".");
}

void blockPlayer(const std::string& username) {
    const int userId = resolveUserId(username);
    if (userId <= 0) {
        return;
    }
    const std::string body =
        "{\"userId\":" + std::to_string(userId) + ",\"blocked\":true}";
    const linear::http::Response response = linear::http::request(
        "POST", automaticWebServerUrl() + "/api/blocks", body, authToken);
    if (!response.ok()) {
        std::string message = Auth::jsonStringField(response.body, "error");
        if (message.empty()) {
            message = "The site did not take the block.";
        }
        setMenuStatus(message, true);
        return;
    }
    setMenuStatus("Blocked " + username + " on the site.");
}

void sendReport() {
    const bool aboutPlayer = reportTargetKind == 1 && !reportTargetName.empty();
    int targetId = launchGameId;
    if (aboutPlayer) {
        targetId = resolveUserId(reportTargetName);
        if (targetId <= 0) {
            return;
        }
    } else if (targetId <= 0) {
        setMenuStatus("Open a game before reporting one.", true);
        return;
    }

    const std::string body = std::string("{\"targetType\":\"") +
                             (aboutPlayer ? "user" : "game") +
                             "\",\"targetId\":" + std::to_string(targetId) +
                             ",\"reason\":\"" + Auth::jsonEscape(reportReason) + "\"}";
    const linear::http::Response response = linear::http::request(
        "POST", automaticWebServerUrl() + "/api/reports", body, authToken);
    if (!response.ok()) {
        std::string message = Auth::jsonStringField(response.body, "error");
        if (message.empty()) {
            message = "The site did not take the report.";
        }
        setMenuStatus(message, true);
        return;
    }
    reportReason[0] = '\0';
    setMenuStatus(aboutPlayer ? "Report sent about " + reportTargetName + "."
                              : "Report sent about this game.");
}

// A row's action icons are laid out from its right edge inwards, so a name long
// enough to reach them is painted first and covered by them: the row then reads as
// a nameless entry whose buttons belong to nobody. Cut the name to the room the
// icons leave and mark the cut.
std::string fitTextToWidth(const std::string& text, float width) {
    if (width <= 0.0f) {
        return std::string();
    }
    if (LinearUI::CalcTextSize(text.c_str()).x <= width) {
        return text;
    }
    const std::string tail = "...";
    std::string cut = text;
    while (!cut.empty() && LinearUI::CalcTextSize((cut + tail).c_str()).x > width) {
        cut.pop_back();
        // Remove a whole UTF-8 sequence rather than half of one.
        while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80) {
            cut.pop_back();
        }
    }
    return cut + tail;
}

// The people in this session, the account itself first: that is the list a
// player opens the menu to look at.
void drawPeopleRows(float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();

    struct Person {
        std::string name;
        linearmath::vec3 head;
        linearmath::vec3 torso;
        bool isMe = false;
    };
    std::vector<Person> people;
    people.push_back(Person{std::string(myUsername), currentAvatar.headColor,
                            currentAvatar.torsoColor, true});
    for (const PlayerInfo& player : playerList) {
        const std::string name =
            PacketProtocol::fixedString(player.username, sizeof(player.username));
        // The local player is the first row whatever the server calls them. The id
        // is what says so: the client joins before its token has been verified, so
        // its own name arrives from the server under the account name while the
        // menu was still calling it "Guest", and comparing names put the same
        // player in this list twice - once as you, once as a stranger with Add
        // Friend, Block and Report buttons.
        if (name.empty() || player.playerId == myPlayerId) {
            continue;
        }
        people.push_back(
            Person{name,
                   linearmath::vec3(player.headColor[0], player.headColor[1], player.headColor[2]),
                   linearmath::vec3(player.torsoColor[0], player.torsoColor[1],
                                  player.torsoColor[2]),
                   false});
    }

    const float rowHeight = UiScale::Px(56.0f, uiScale);
    const float tile = UiScale::Px(32.0f, uiScale);
    const float mark = UiScale::Px(30.0f, uiScale);
    const float actionWidth = UiScale::Px(112.0f, uiScale);
    const float actionHeight = UiScale::Px(28.0f, uiScale);
    const float gap = UiScale::Px(6.0f, uiScale);
    const float edge = UiScale::Px(10.0f, uiScale);

    for (std::size_t index = 0; index < people.size(); ++index) {
        const Person& person = people[index];
        LinearUI::PushID(static_cast<int>(index));
        const LinearVec2 origin = LinearUI::GetCursorScreenPos();
        const float width =
            std::max(UiScale::Px(300.0f, uiScale), LinearUI::GetContentRegionAvail().x);
        const LinearVec2 maxCorner(origin.x + width, origin.y + rowHeight);

        // The row is a target for the eye before it is a target for the mouse, so
        // the whole strip lights up together. A hairline under it is the only
        // division: a filled card per person would chop the list into boxes.
        const LinearVec2 mouse = LinearUI::GetIO().MousePos;
        const bool hovered = mouse.x >= origin.x && mouse.x <= maxCorner.x && mouse.y >= origin.y &&
                             mouse.y <= maxCorner.y;
        LinearDrawList* draw = LinearUI::GetWindowDrawList();
        if (hovered) {
            // A wash of the text colour rather than a grey plate: it keeps the
            // row's secondary line readable on both palettes.
            draw->AddRectFilled(origin, maxCorner,
                                packedColor(fadedColor(palette.text, 0.06f)));
        }
        draw->AddLine(LinearVec2(origin.x, maxCorner.y), LinearVec2(maxCorner.x, maxCorner.y),
                      packedColor(palette.border), chrome::kOutline);
        drawMenuAvatar(draw, LinearVec2(origin.x + edge, origin.y + (rowHeight - tile) * 0.5f),
                       tile, person.head, person.torso);

        const float textX = origin.x + edge + tile + UiScale::Px(12.0f, uiScale);
        // What the icons below will take, so the name is cut to what is left
        // rather than painted underneath them.
        float reserved = mark;
        if (!person.isMe) {
            reserved += (mark + gap) * 2 + actionWidth + gap;
        }
        const float nameWidth = std::max(0.0f, (maxCorner.x - edge - reserved - gap) - textX);
        const std::string shownName = fitTextToWidth(person.name, nameWidth);
        const LinearVec2 nameSize = LinearUI::CalcTextSize(shownName.c_str());
        const std::string handle = linear::client_menu::handle(person.name);
        const std::string shownHandle = fitTextToWidth(handle, nameWidth);
        const float lineGap = UiScale::Px(2.0f, uiScale);
        const float textHeight = handle.empty() ? nameSize.y : nameSize.y * 2.0f + lineGap;
        const float textY = origin.y + (rowHeight - textHeight) * 0.5f;
        LinearUI::GetWindowDrawList()->AddText(LinearVec2(textX, textY),
                                               packedColor(palette.text), shownName.c_str());
        if (!shownHandle.empty()) {
            draw->AddText(LinearVec2(textX, textY + nameSize.y + lineGap),
                          packedColor(palette.muted), shownHandle.c_str());
        }

        // Laid out from the right edge inwards, so a row that has no block or
        // report mark never shifts the things that come before it.
        float right = maxCorner.x - edge;
        if (!person.isMe) {
            right -= actionWidth;
            LinearUI::SetCursorScreenPos(
                LinearVec2(right, origin.y + (rowHeight - actionHeight) * 0.5f));
            if (chrome::button("Add friend", LinearVec2(actionWidth, actionHeight),
                               chrome::Tone::Quiet)) {
                requestFriend(person.name);
            }
            right -= gap;
        }

        const float markY = origin.y + (rowHeight - mark) * 0.5f;
        if (!person.isMe) {
            right -= mark;
            LinearUI::SetCursorScreenPos(LinearVec2(right, markY));
            if (menuIconButton(MENU_ICON_BLOCK, "Block on the site", mark)) {
                blockPlayer(person.name);
            }
            right -= gap;

            right -= mark;
            LinearUI::SetCursorScreenPos(LinearVec2(right, markY));
            if (menuIconButton(MENU_ICON_FLAG, "Report this player", mark)) {
                setReportTarget(person.name);
                setMenuStatus(std::string());
                escapeMenuTab = ESCAPE_TAB_REPORT;
            }
            right -= gap;
        }

        right -= mark;
        LinearUI::SetCursorScreenPos(LinearVec2(right, markY));
        if (menuIconButton(MENU_ICON_SEARCH, "Open profile on the site", mark)) {
            // The account's own row has no id to look up: the search this would
            // ask leaves the caller out, and /profile is the signed-in account.
            const std::string url =
                person.isMe ? automaticWebServerUrl() + "/profile"
                            : linear::client_menu::profileUrl(automaticWebServerUrl(),
                                                            resolveUserId(person.name));
            if (!url.empty()) {
                Auth::openBrowser(url);
            }
        }

        LinearUI::SetCursorScreenPos(LinearVec2(origin.x, maxCorner.y));
        // Moving the cursor below the row has to be followed by an item: a window
        // whose last call is a cursor move that grew it fails linearui's assert, and
        // the empty item is what tells the list how tall the row was.
        LinearUI::Dummy(LinearVec2(0.0f, 0.0f));
        LinearUI::PopID();
    }
}

}  // namespace

void renderAuthMenu(float uiScale) {
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float panelWidth =
        std::min(display.x - UiScale::Px(40.0f, uiScale), UiScale::Px(440.0f, uiScale));
    const float panelHeight = UiScale::Px(372.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2((display.x - panelWidth) * 0.5f,
                                          (display.y - panelHeight) * 0.5f),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(panelWidth, panelHeight), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    if (LinearUI::Begin("PlayerAuth", nullptr, overlayFlags())) {
        chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::None);
        // The mark sits in the panel's corner rather than in the flow: the panel
        // has a fixed height, and a longer sign-in message must not push the
        // buttons out of it.
        const float markSize = UiScale::Px(26.0f, uiScale);
        const LinearVec2 panel = LinearUI::GetWindowPos();
        linear::ui::logo::drawMark(
            LinearUI::GetWindowDrawList(),
            LinearVec2(panel.x + panelWidth - markSize - UiScale::Px(16.0f, uiScale),
                       panel.y + UiScale::Px(14.0f, uiScale)),
            markSize);

        LinearUI::TextUnformatted("Sign in");
        note("Your worlds, friends and scores live on the website. A site that is not running "
             "only means signing in again later.");

        if (std::strlen(authToken) > 0) {
            LinearUI::Spacing();
            LinearUI::Text("Signed in as %s", myUsername);
            if (chrome::button("Continue", LinearVec2(-1, UiScale::Px(40.0f, uiScale)),
                               chrome::Tone::Primary)) {
                currentState = MENU_PLAY_CHOICE;
            }
        }

        LinearUI::Spacing();
        if (chrome::button(waitingForWebLogin ? "Waiting for the site" : "Sign in on the website",
                           LinearVec2(-1, UiScale::Px(42.0f, uiScale)),
                           chrome::Tone::Primary)) {
            std::string loginUrl;
            std::string error;
            if (startAuthCallback(loginUrl, error)) {
                Auth::openBrowser(loginUrl);
                showLoginError = false;
            } else {
                showLoginError = true;
                copyToBuffer(loginErrorMsg, sizeof(loginErrorMsg), error);
            }
        }

        if (chrome::button("Create an account", LinearVec2(-1, UiScale::Px(36.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            Auth::openBrowser(automaticWebServerUrl() + "/signup");
        }

        if (chrome::button("Play as a guest", LinearVec2(-1, UiScale::Px(36.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            authToken[0] = '\0';
            accountCoins = 0;
            copyToBuffer(myUsername, sizeof(myUsername), "Guest");
            currentState = MENU_PLAY_CHOICE;
            showLoginError = false;
        }

        if (showLoginError) {
            LinearUI::PushStyleColor(LinearUICol_Text, linear::ui::theme::error());
            LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                      LinearUI::GetContentRegionAvail().x);
            LinearUI::TextWrapped("%s", loginErrorMsg);
            LinearUI::PopTextWrapPos();
            LinearUI::PopStyleColor();
        }
    }
    LinearUI::End();
    LinearUI::PopStyleColor();
}

void loadDiscoverGames() {
    discoverError.clear();
    const std::string response = Auth::httpGet(automaticWebServerUrl() + "/api/games");
    if (response.empty()) {
        discoverLoaded = false;
        discoverError = "Could not reach the website. Start it, then press Refresh.";
        return;
    }

    std::string parseError;
    const linear::web::Json root = linear::web::Json::parse(response, &parseError);
    if (!root.isObject()) {
        discoverLoaded = false;
        discoverError = parseError.empty() ? "The website sent a game list the player could not read."
                                           : parseError;
        return;
    }

    discoverGames.clear();
    const linear::web::Json& games = root.member("games");
    if (games.isArray()) {
        for (const linear::web::Json& item : games.elements()) {
            DiscoverGame game;
            game.id = static_cast<int>(item.member("id").asInteger());
            game.title = item.member("title").asString();
            game.owner = item.member("ownerUsername").asString();
            game.description = item.member("description").asString();
            game.partsCount = static_cast<int>(item.member("stats").member("partsCount").asInteger());
            game.launchCount = static_cast<int>(item.member("stats").member("launchCount").asInteger());
            if (game.id > 0 && !game.title.empty()) {
                discoverGames.push_back(game);
            }
        }
    }
    discoverLoaded = true;
}

bool joinDiscoveredGame(const DiscoverGame& game, std::string& error) {
    if (std::strlen(authToken) == 0) {
        error = "Sign in to join a game.";
        return false;
    }

    const std::string response = Auth::httpPost(
        automaticWebServerUrl() + "/api/games/" + std::to_string(game.id) + "/play",
        "{\"launchClient\":false}",
        authToken);
    if (response.empty()) {
        error = "Could not reach the website to start the game.";
        return false;
    }

    std::string parseError;
    const linear::web::Json root = linear::web::Json::parse(response, &parseError);
    if (!root.isObject() || !root.member("success").asBool(false)) {
        const std::string message = root.member("error").asString();
        error = !message.empty() ? message : "The website could not start that game.";
        return false;
    }

    const linear::web::Json& launch = root.member("launch");
    const std::string host = launch.member("host").asString();
    const int port = static_cast<int>(launch.member("port").asInteger());
    if (port <= 0) {
        error = "The website did not report a server port.";
        return false;
    }

    if (!host.empty()) {
        copyToBuffer(serverIP, sizeof(serverIP), host);
    }
    serverPort = port;
    launchGameId = game.id;
    return connectToServer(error);
}

void renderPlayMenu(float uiScale) {
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float panelWidth =
        std::min(display.x - UiScale::Px(40.0f, uiScale), UiScale::Px(440.0f, uiScale));
    const float panelHeight = UiScale::Px(324.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2((display.x - panelWidth) * 0.5f,
                                          (display.y - panelHeight) * 0.5f),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(panelWidth, panelHeight), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    if (LinearUI::Begin("PlayMenu", nullptr, overlayFlags())) {
        chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::None);
        LinearUI::Text("Welcome, %s", myUsername);
        if (std::strlen(authToken) > 0) {
            LinearUI::SameLine();
            LinearUI::PushStyleColor(LinearUICol_Text, linear::ui::theme::muted());
            LinearUI::Text("  %d coins", accountCoins);
            LinearUI::PopStyleColor();
        } else {
            note("You are playing as a guest. Sign in to join games and keep your scores.");
        }
        LinearUI::Spacing();

        if (chrome::button("Browse games", LinearVec2(-1, UiScale::Px(44.0f, uiScale)),
                           chrome::Tone::Primary)) {
            currentState = MENU_GAMES;
            if (!discoverLoaded) {
                loadDiscoverGames();
            }
        }

        if (chrome::button("Open the website", LinearVec2(-1, UiScale::Px(36.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            Auth::openBrowser(automaticWebServerUrl() + "/games");
            showLoginError = false;
        }

        if (chrome::button("Switch account", LinearVec2(-1, UiScale::Px(36.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            currentState = MENU_AUTH_CHOICE;
            showLoginError = false;
        }

        if (showLoginError) {
            LinearUI::PushStyleColor(LinearUICol_Text, linear::ui::theme::error());
            LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                      LinearUI::GetContentRegionAvail().x);
            LinearUI::TextWrapped("%s", loginErrorMsg);
            LinearUI::PopTextWrapPos();
            LinearUI::PopStyleColor();
        }
    }
    LinearUI::End();
    LinearUI::PopStyleColor();
}

void renderGamesMenu(float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float panelWidth =
        std::min(display.x - UiScale::Px(40.0f, uiScale), UiScale::Px(720.0f, uiScale));
    const float panelHeight =
        std::min(display.y - UiScale::Px(40.0f, uiScale), UiScale::Px(600.0f, uiScale));
    LinearUI::SetNextWindowPos(LinearVec2((display.x - panelWidth) * 0.5f,
                                          (display.y - panelHeight) * 0.5f),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(panelWidth, panelHeight), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    if (LinearUI::Begin("GamesMenu", nullptr, overlayFlags())) {
        chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::Top);
        LinearUI::TextUnformatted("Games");
        LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
        LinearUI::SameLine();
        LinearUI::Text("%d published",
                       static_cast<int>(discoverGames.size()));
        LinearUI::PopStyleColor();

        LinearUI::Spacing();
        if (chrome::button("Refresh", LinearVec2(UiScale::Px(88.0f, uiScale),
                                                  UiScale::Px(30.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            loadDiscoverGames();
        }
        LinearUI::SameLine();
        if (chrome::button("Back", LinearVec2(UiScale::Px(72.0f, uiScale),
                                               UiScale::Px(30.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            currentState = MENU_PLAY_CHOICE;
        }
        LinearUI::Spacing();

        const bool signedIn = std::strlen(authToken) > 0;
        if (!signedIn) {
            LinearUI::PushStyleColor(LinearUICol_Text, palette.warning);
            LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                      LinearUI::GetContentRegionAvail().x);
            LinearUI::TextWrapped("Browsing as a guest. Sign in to join a game.");
            LinearUI::PopTextWrapPos();
            LinearUI::PopStyleColor();
            if (chrome::button("Sign in", LinearVec2(-1, UiScale::Px(32.0f, uiScale)),
                               chrome::Tone::Primary)) {
                currentState = MENU_AUTH_CHOICE;
            }
            LinearUI::Spacing();
        }

        if (!discoverError.empty()) {
            LinearUI::PushStyleColor(LinearUICol_Text, palette.error);
            LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                      LinearUI::GetContentRegionAvail().x);
            LinearUI::TextWrapped("%s", discoverError.c_str());
            LinearUI::PopTextWrapPos();
            LinearUI::PopStyleColor();
        }

        LinearUI::BeginChild("GameList", LinearVec2(0, 0), false);
        if (discoverGames.empty()) {
            note(discoverLoaded ? "No public games have been published yet."
                                : "No games loaded yet. Press Refresh to try again.");
        }

        LinearDrawList* draw = LinearUI::GetWindowDrawList();
        for (const DiscoverGame& game : discoverGames) {
            LinearUI::PushID(game.id);
            const float playWidth = UiScale::Px(72.0f, uiScale);
            const float playHeight = UiScale::Px(30.0f, uiScale);
            const LinearVec2 origin = LinearUI::GetCursorScreenPos();
            const float rowWidth = LinearUI::GetContentRegionAvail().x;
            // Where the row's own text will end, before the Play plate is placed
            // beside it: a cursor moved up to the button must come back down to
            // here, or the next row is drawn over this one's description.
            float textBottom = origin.y;

            // Title over its numbers, with Play at the right edge on the title's
            // line: the action belongs to the row, not to a card around it.
            const LinearVec2 titleSize = LinearUI::CalcTextSize(game.title.c_str());
            draw->AddText(origin, packedColor(palette.text), game.title.c_str());
            LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
            LinearUI::SetCursorScreenPos(LinearVec2(origin.x, origin.y + titleSize.y +
                                                                  UiScale::Px(2.0f, uiScale)));
            LinearUI::Text("%s  %d parts  %d launches",
                           game.owner.empty() ? "unknown" : game.owner.c_str(), game.partsCount,
                           game.launchCount);
            LinearUI::PopStyleColor();
            if (!game.description.empty()) {
                LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
                LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                          LinearUI::GetContentRegionAvail().x - playWidth);
                LinearUI::TextWrapped("%s", game.description.c_str());
                LinearUI::PopTextWrapPos();
                LinearUI::PopStyleColor();
            }
            textBottom = LinearUI::GetCursorScreenPos().y;

            LinearUI::SetCursorScreenPos(
                LinearVec2(origin.x + rowWidth - playWidth,
                           origin.y + (titleSize.y - playHeight) * 0.5f));
            if (!signedIn) LinearUI::BeginDisabled();
            if (chrome::button("Play", LinearVec2(playWidth, playHeight),
                               chrome::Tone::Primary)) {
                std::string joinError;
                if (!joinDiscoveredGame(game, joinError)) {
                    discoverError = joinError;
                }
            }
            if (!signedIn) LinearUI::EndDisabled();

            const float rowBottom = std::max(textBottom, origin.y + playHeight) +
                                    UiScale::Px(8.0f, uiScale);
            LinearUI::SetCursorScreenPos(LinearVec2(origin.x, rowBottom));
            draw->AddLine(LinearVec2(origin.x, rowBottom),
                          LinearVec2(origin.x + rowWidth, rowBottom),
                          packedColor(palette.border), chrome::kOutline);
            LinearUI::Dummy(LinearVec2(rowWidth, UiScale::Px(10.0f, uiScale)));
            LinearUI::PopID();
        }
        LinearUI::EndChild();
    }
    LinearUI::End();
    LinearUI::PopStyleColor();
}

void renderTopBar(std::deque<Part>& parts, PhysicsWorld& physicsWorld, float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float width = std::min(UiScale::Px(340.0f, uiScale), display.x - UiScale::Px(32.0f, uiScale));
    // A strip is a row of 28-pixel controls in 8 pixels of air: the height is
    // the row plus its padding, so nothing overflows the plate it is drawn on.
    const float height = UiScale::Px(44.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2((display.x - width) * 0.5f, UiScale::Px(12.0f, uiScale)),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(width, height), LinearUICond_Always);

    const float padX = UiScale::Px(16.0f, uiScale);
    const float padY = UiScale::Px(8.0f, uiScale);
    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding, LinearVec2(padX, padY));
    if (LinearUI::Begin("TopBarHud", nullptr, overlayFlags())) {
        LinearDrawList* draw = LinearUI::GetWindowDrawList();
        chrome::windowPlate(draw, chrome::Edge::Bottom);
        const LinearVec2 origin = LinearUI::GetCursorScreenPos();
        const float buttonHeight = UiScale::Px(28.0f, uiScale);
        // The state is a square of ink, not a word with a dot: the same shape as
        // everything else on these plates, and readable from the corner of an eye.
        const float dot = UiScale::Px(8.0f, uiScale);
        const bool online = currentState == ONLINE;
        draw->AddRectFilled(LinearVec2(origin.x, origin.y + (buttonHeight - dot) * 0.5f),
                            LinearVec2(origin.x + dot,
                                       origin.y + (buttonHeight + dot) * 0.5f),
                            packedColor(online ? palette.ok : palette.muted));

        const LinearVec2 labelSize =
            LinearUI::CalcTextSize(online ? "Online" : "Offline");
        draw->AddText(LinearVec2(origin.x + dot + UiScale::Px(10.0f, uiScale),
                                 origin.y + (buttonHeight - labelSize.y) * 0.5f),
                      packedColor(palette.text), online ? "Online" : "Offline");

        const float debugWidth = UiScale::Px(80.0f, uiScale);
        const float leaveWidth = UiScale::Px(92.0f, uiScale);
        const float gap = UiScale::Px(8.0f, uiScale);
        const float right = LinearUI::GetWindowPos().x + width - padX;
        LinearUI::SetCursorScreenPos(
            LinearVec2(right - leaveWidth - gap - debugWidth, origin.y));
        if (chrome::button(showDebugGui ? "Hide debug" : "Debug",
                           LinearVec2(debugWidth, buttonHeight), chrome::Tone::Quiet)) {
            showDebugGui = !showDebugGui;
        }
        LinearUI::SameLine();
        if (chrome::button("Leave game", LinearVec2(leaveWidth, buttonHeight),
                           chrome::Tone::Danger)) {
            leaveCurrentGame(parts, physicsWorld);
        }
    }
    LinearUI::End();
    LinearUI::PopStyleVar();
    LinearUI::PopStyleColor();
}

void renderPlayerList(float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float margin = UiScale::Px(16.0f, uiScale);
    const float width = std::clamp(display.x * 0.22f, UiScale::Px(238.0f, uiScale),
                                   UiScale::Px(320.0f, uiScale));
    const float rowHeight = UiScale::Px(30.0f, uiScale);
    const float headerHeight = UiScale::Px(44.0f, uiScale);
    const float height = std::clamp(
        headerHeight + rowHeight * static_cast<float>(playerList.size() + 1),
        UiScale::Px(120.0f, uiScale), display.y * 0.46f);

    LinearUI::SetNextWindowPos(LinearVec2(display.x - width - margin, margin), LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(width, height), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding,
                           LinearVec2(UiScale::Px(16.0f, uiScale), UiScale::Px(8.0f, uiScale)));
    if (LinearUI::Begin("PlayerListHud", nullptr, overlayFlags())) {
        LinearDrawList* draw = LinearUI::GetWindowDrawList();
        chrome::windowPlate(draw, chrome::Edge::Left);

        int count = 1;
        for (const auto& player : playerList) {
            if (player.playerId != myPlayerId) {
                ++count;
            }
        }
        const float contentWidth = LinearUI::GetContentRegionAvail().x;
        LinearUI::TextUnformatted("Players");
        const std::string countText = std::to_string(count);
        const float countWidth = LinearUI::CalcTextSize(countText.c_str()).x;
        const LinearVec2 headerOrigin = LinearUI::GetCursorScreenPos();
        draw->AddText(LinearVec2(headerOrigin.x + contentWidth - countWidth,
                                 headerOrigin.y - LinearUI::GetTextLineHeightWithSpacing()),
                      packedColor(palette.muted), countText.c_str());

        // The one number a world keeps for a player (player.Score) is drawn twice:
        // right-aligned as a number, so a score that grows from 9 to 10 does not
        // shift the column, and as a rail under the name, measured against the
        // best score here, which is what a scoreboard is actually for.
        const auto scoreOf = [](int playerId) {
            const auto found = playerScores.find(playerId);
            return found == playerScores.end() ? 0 : found->second;
        };
        int best = 0;
        for (const auto& player : playerList) {
            best = std::max(best, scoreOf(player.playerId));
        }
        best = std::max(best, scoreOf(myPlayerId));

        struct Row {
            std::string name;
            int score = 0;
            bool me = false;
        };
        std::vector<Row> rows;
        rows.push_back(Row{std::string(myUsername), scoreOf(myPlayerId), true});
        for (const auto& player : playerList) {
            if (player.playerId == myPlayerId) continue;
            const std::string username =
                PacketProtocol::fixedString(player.username, sizeof(player.username));
            rows.push_back(Row{username.empty() ? "Player" : username,
                               scoreOf(player.playerId), false});
        }

        const float listTop = LinearUI::GetCursorScreenPos().y;
        draw->AddLine(LinearVec2(LinearUI::GetWindowPos().x + UiScale::Px(4.0f, uiScale),
                                 listTop - UiScale::Px(6.0f, uiScale)),
                      LinearVec2(LinearUI::GetWindowPos().x + width,
                                 listTop - UiScale::Px(6.0f, uiScale)),
                      packedColor(palette.border), chrome::kOutline);

        for (std::size_t index = 0; index < rows.size(); ++index) {
            const Row& row = rows[index];
            const float top = listTop + rowHeight * static_cast<float>(index);
            const float left = LinearUI::GetWindowPos().x + UiScale::Px(4.0f, uiScale);
            if (row.me) {
                draw->AddRectFilled(LinearVec2(left, top + UiScale::Px(2.0f, uiScale)),
                                    LinearVec2(left + chrome::kEdge,
                                               top + rowHeight - UiScale::Px(4.0f, uiScale)),
                                    packedColor(palette.accentStrong));
            }
            const float nameX = LinearUI::GetWindowPos().x + UiScale::Px(16.0f, uiScale);
            const float textY = top + UiScale::Px(2.0f, uiScale);
            const std::string shown = fitTextToWidth(row.name, contentWidth * 0.72f);
            draw->AddText(LinearVec2(nameX, textY),
                          packedColor(row.me ? palette.text : palette.text), shown.c_str());

            const std::string text = std::to_string(row.score);
            const float numberWidth = LinearUI::CalcTextSize(text.c_str()).x;
            // A zero is what every player has until a script says otherwise, so
            // it is left out rather than filling the column with noughts.
            if (row.score != 0) {
                draw->AddText(
                    LinearVec2(nameX + contentWidth - UiScale::Px(12.0f, uiScale) - numberWidth,
                               textY),
                    packedColor(palette.text), text.c_str());
            }
            if (best > 0 && row.score > 0) {
                const float railWidth = contentWidth - UiScale::Px(12.0f, uiScale);
                chrome::scoreRail(draw,
                                  LinearVec2(nameX, top + rowHeight - UiScale::Px(8.0f, uiScale)),
                                  railWidth,
                                  static_cast<float>(row.score) / static_cast<float>(best));
            }
        }
        LinearUI::Dummy(LinearVec2(0.0f, rowHeight * static_cast<float>(rows.size()) +
                                             UiScale::Px(6.0f, uiScale)));
    }
    LinearUI::End();
    LinearUI::PopStyleVar();
    LinearUI::PopStyleColor();
}

void renderChat(float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float margin = UiScale::Px(16.0f, uiScale);
    const float width = std::clamp(display.x * 0.32f, UiScale::Px(300.0f, uiScale),
                                   UiScale::Px(420.0f, uiScale));
    const float height = std::clamp(display.y * 0.28f, UiScale::Px(190.0f, uiScale),
                                    UiScale::Px(300.0f, uiScale));

    // Below the corner menu button, which owns the corner itself.
    LinearUI::SetNextWindowPos(LinearVec2(margin, margin + UiScale::Px(44.0f, uiScale)),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(width, height), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding,
                           LinearVec2(UiScale::Px(16.0f, uiScale), UiScale::Px(8.0f, uiScale)));
    if (LinearUI::Begin("ChatHud", nullptr, overlayFlags())) {
        // The accent sits on the edge that faces the view, as on every other
        // plate, so both side panels carry the same line in the same place.
        chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::Right);
        LinearUI::TextUnformatted("Chat");
        LinearUI::BeginChild("ChatMessages", LinearVec2(0, -UiScale::Px(38.0f, uiScale)), false);
        for (const auto& line : chatLines) {
            if (line.system) {
                LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
                LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                          LinearUI::GetContentRegionAvail().x);
                LinearUI::TextWrapped("%s", line.message.c_str());
                LinearUI::PopTextWrapPos();
                LinearUI::PopStyleColor();
            } else {
                // The name carries the accent and the words do not, so a busy
                // channel is read by speaker first.
                LinearUI::PushStyleColor(LinearUICol_Text, palette.accentStrong);
                LinearUI::TextUnformatted(line.username.c_str());
                LinearUI::PopStyleColor();
                LinearUI::SameLine(0.0f, UiScale::Px(6.0f, uiScale));
                LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                          LinearUI::GetContentRegionAvail().x);
                LinearUI::TextWrapped("%s", line.message.c_str());
                LinearUI::PopTextWrapPos();
            }
        }
        if (LinearUI::GetScrollY() >= LinearUI::GetScrollMaxY() - 4.0f) {
            LinearUI::SetScrollHereY(1.0f);
        }
        LinearUI::EndChild();

        LinearUI::SetNextItemWidth(-UiScale::Px(66.0f, uiScale));
        bool enterPressed = LinearUI::InputText("##chatInput", chatInput, sizeof(chatInput),
                                               LinearUIInputTextFlags_EnterReturnsTrue);
        LinearUI::SameLine();
        if (chrome::button("Send", LinearVec2(UiScale::Px(58.0f, uiScale),
                                              UiScale::Px(26.0f, uiScale)),
                           chrome::Tone::Quiet) ||
            enterPressed) {
            sendChatMessage();
        }
    }
    LinearUI::End();
    LinearUI::PopStyleVar();
    LinearUI::PopStyleColor();
}

void renderBottomHud(float uiScale) {
    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float width = std::min(display.x - UiScale::Px(32.0f, uiScale),
                                 UiScale::Px(452.0f, uiScale));
    const float height = UiScale::Px(100.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2((display.x - width) * 0.5f,
                                          display.y - height - UiScale::Px(16.0f, uiScale)),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(width, height), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding,
                           LinearVec2(UiScale::Px(16.0f, uiScale), UiScale::Px(8.0f, uiScale)));
    if (LinearUI::Begin("BottomHud", nullptr, overlayFlags())) {
        LinearDrawList* draw = LinearUI::GetWindowDrawList();
        chrome::windowPlate(draw, chrome::Edge::Top);

        const LinearVec2 origin = LinearUI::GetCursorScreenPos();
        const float slotSize = UiScale::Px(40.0f, uiScale);
        const float slotGap = UiScale::Px(6.0f, uiScale);
        for (int slotIndex = 0; slotIndex < 5; ++slotIndex) {
            chrome::slot(draw,
                         LinearVec2(origin.x + (slotSize + slotGap) * static_cast<float>(slotIndex),
                                    origin.y),
                         slotSize, slotIndex + 1);
        }

        // The strip is the one surface that must answer "can I keep going", so the
        // health sits on it as notches rather than in a panel of its own.
        float health = myCharacter ? myCharacter->health : 100.0f;
        float maxHealth = myCharacter ? myCharacter->maxHealth : 100.0f;
        const float fraction =
            maxHealth > 0.0f ? std::clamp(health / maxHealth, 0.0f, 1.0f) : 0.0f;
        const float contentWidth = LinearUI::GetContentRegionAvail().x;
        const float meterY = origin.y + slotSize + UiScale::Px(14.0f, uiScale);
        const std::string hp = std::to_string(static_cast<int>(health + 0.5f)) + " / " +
                               std::to_string(static_cast<int>(maxHealth + 0.5f));
        const float hpWidth = LinearUI::CalcTextSize(hp.c_str()).x;
        draw->AddText(LinearVec2(origin.x, meterY), packedColor(palette.muted), "Health");
        draw->AddText(LinearVec2(origin.x + contentWidth - hpWidth, meterY),
                      packedColor(palette.muted), hp.c_str());
        chrome::notches(draw,
                        LinearVec2(origin.x, meterY + UiScale::Px(20.0f, uiScale)),
                        contentWidth, UiScale::Px(6.0f, uiScale), fraction, fraction <= 0.35f);

        if (vehicleDriverId == myPlayerId) {
            const std::string speed = std::to_string(linear::vehicle::speedKmh(vehicleSpeed));
            const std::string unit = " km/h";
            const float speedWidth = LinearUI::CalcTextSize(speed.c_str()).x;
            const float unitWidth = LinearUI::CalcTextSize(unit.c_str()).x;
            draw->AddText(LinearVec2(origin.x + contentWidth - speedWidth - unitWidth,
                                     origin.y + UiScale::Px(8.0f, uiScale)),
                          packedColor(palette.text), speed.c_str());
            draw->AddText(LinearVec2(origin.x + contentWidth - unitWidth,
                                     origin.y + UiScale::Px(8.0f, uiScale)),
                          packedColor(palette.muted), unit.c_str());
        }
        LinearUI::Dummy(LinearVec2(0.0f, 0.0f));
    }
    LinearUI::End();
    LinearUI::PopStyleVar();
    LinearUI::PopStyleColor();
}

void renderDeathOverlay(float uiScale) {
    if (!playerIsDead) return;

    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    LinearUI::SetNextWindowPos(LinearVec2(0.0f, 0.0f), LinearUICond_Always);
    LinearUI::SetNextWindowSize(display, LinearUICond_Always);
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding, LinearVec2(0.0f, 0.0f));
    LinearUI::PushStyleColor(LinearUICol_WindowBg, linear::ui::theme::overlay(0.55f));
    LinearUI::Begin("DeathBackdrop", nullptr,
                 LinearUIWindowFlags_NoDecoration | LinearUIWindowFlags_NoSavedSettings |
                 LinearUIWindowFlags_NoMove | LinearUIWindowFlags_NoNav |
                 LinearUIWindowFlags_NoFocusOnAppearing | LinearUIWindowFlags_NoBringToFrontOnFocus);
    LinearUI::End();
    LinearUI::PopStyleColor();
    LinearUI::PopStyleVar();

    const float width = std::min(UiScale::Px(320.0f, uiScale), display.x - UiScale::Px(40.0f, uiScale));
    const float height = UiScale::Px(64.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2((display.x - width) * 0.5f,
                                          display.y * 0.5f - height * 0.5f),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(width, height), LinearUICond_Always);
    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding,
                           LinearVec2(UiScale::Px(16.0f, uiScale), UiScale::Px(8.0f, uiScale)));
    if (LinearUI::Begin("DeathNotice", nullptr, overlayFlags())) {
        chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::Top);
        LinearUI::PushStyleColor(LinearUICol_Text, linear::ui::theme::error());
        LinearUI::TextUnformatted("You died");
        LinearUI::PopStyleColor();
        const int seconds = std::max(1, static_cast<int>(respawnCountdown + 0.999f));
        LinearUI::PushStyleColor(LinearUICol_Text, linear::ui::theme::muted());
        LinearUI::Text("Back at the spawn point in %d", seconds);
        LinearUI::PopStyleColor();
    }
    LinearUI::End();
    LinearUI::PopStyleVar();
    LinearUI::PopStyleColor();
}

// The Esc key and the button in the corner open the same menu, so both come
// through here rather than each doing half of it.
void openEscapeMenu() {
    escapeMenuOpen = true;
    escapeMenuTab = ESCAPE_TAB_PEOPLE;
    menuStatus.clear();
    applyCursorCapture();
}

// Where a game puts its menu: a square in the top-left corner, so a player who
// never learned the Esc key still finds it. Chat sits below it rather than under.
void renderMenuButton(float uiScale) {
    const float margin = UiScale::Px(16.0f, uiScale);
    const float size = UiScale::Px(40.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2(margin, margin), LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(size, size), LinearUICond_Always);
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding, LinearVec2(0.0f, 0.0f));
    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    if (LinearUI::Begin("MenuButtonHud", nullptr, overlayFlags())) {
        if (menuIconButton(MENU_ICON_MENU, "Menu (Esc)", size)) {
            openEscapeMenu();
        }
    }
    LinearUI::End();
    LinearUI::PopStyleColor();
    LinearUI::PopStyleVar();
}

// The first screen: the window is up and the saved sign-in is being checked, so
// the client says what it is doing instead of showing an empty frame.
void renderLoadingScreen(float uiScale) {
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;
    const float panelWidth =
        std::min(display.x - UiScale::Px(40.0f, uiScale), UiScale::Px(400.0f, uiScale));
    const float panelHeight = UiScale::Px(140.0f, uiScale);
    LinearUI::SetNextWindowPos(LinearVec2((display.x - panelWidth) * 0.5f,
                                          (display.y - panelHeight) * 0.5f),
                               LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(panelWidth, panelHeight), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    if (LinearUI::Begin("LoadingScreen", nullptr, overlayFlags())) {
        chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::None);
        LinearUI::TextUnformatted("Opening Linear");
        note("Checking the saved sign-in with the website, then opening the menu. A site that "
             "is not running only means signing in again.");
    }
    LinearUI::End();
    LinearUI::PopStyleColor();
}

void renderGameHud(std::deque<Part>& parts, PhysicsWorld& physicsWorld, float uiScale) {
    if (escapeMenuOpen) return;
    if ((currentState != ONLINE && currentState != OFFLINE) || !myCharacter) return;
    renderMenuButton(uiScale);
    if (showChatHud) {
        renderChat(uiScale);
    }
    if (currentState == ONLINE && isConnected && showPlayerListHud) {
        renderPlayerList(uiScale);
    }
    renderTopBar(parts, physicsWorld, uiScale);
    renderBottomHud(uiScale);

    if (currentState == ONLINE && isConnected && myCharacter && vehicleDriverId != myPlayerId &&
        vehiclePartIndex >= 0 && vehiclePartIndex < static_cast<int>(parts.size()) &&
        linear::vehicle::canEnter(parts[vehiclePartIndex].position, myCharacter->getPosition())) {
        const LinearVec2 display = LinearUI::GetIO().DisplaySize;
        const float width = UiScale::Px(148.0f, uiScale);
        const float height = UiScale::Px(38.0f, uiScale);
        LinearUI::SetNextWindowPos(LinearVec2((display.x - width) * 0.5f,
                                              display.y - height - UiScale::Px(122.0f, uiScale)),
                                   LinearUICond_Always);
        LinearUI::SetNextWindowSize(LinearVec2(width, height), LinearUICond_Always);
        LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
        LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding,
                               LinearVec2(UiScale::Px(14.0f, uiScale), UiScale::Px(8.0f, uiScale)));
        if (LinearUI::Begin("VehiclePrompt", nullptr, overlayFlags())) {
            LinearDrawList* draw = LinearUI::GetWindowDrawList();
            chrome::windowPlate(draw, chrome::Edge::None);
            const LinearVec2 origin = LinearUI::GetCursorScreenPos();
            const float cap = UiScale::Px(22.0f, uiScale);
            chrome::keycap(draw, LinearVec2(origin.x, origin.y - UiScale::Px(4.0f, uiScale)), cap,
                           "E");
            const LinearVec2 textSize = LinearUI::CalcTextSize("Drive");
            draw->AddText(LinearVec2(origin.x + cap + UiScale::Px(10.0f, uiScale),
                                     origin.y + (cap - textSize.y) * 0.5f -
                                         UiScale::Px(4.0f, uiScale)),
                          packedColor(linear::ui::theme::text()), "Drive");
            LinearUI::Dummy(LinearVec2(0.0f, 0.0f));
        }
        LinearUI::End();
        LinearUI::PopStyleVar();
        LinearUI::PopStyleColor();
    }
    // Drawn last: while dead the server holds the character still, so the player
    // needs to know why the controls stopped responding.
    renderDeathOverlay(uiScale);
}

// One place decides whether the mouse is captured, and it decides from the state the
// player is in rather than from whichever event changed it: shift lock, a held right
// button, the Esc menu, and death. The other paths only change that state. Before this,
// every one of them set the platform mode itself, so a teleport correction arriving while
// shift lock was on handed the cursor back to the desktop: it slid across the screen until
// the next mouse move grabbed it again, which hid it and snapped it to the middle, over
// and over for as long as the player moved the mouse.
void applyCursorCapture() {
    LINEARWINwindow* window = linearwinGetCurrentContext();
    if (!window) return;

    const bool inGame = currentState == ONLINE || currentState == OFFLINE;
    // Right click only looks when the view is the thing being clicked: a right click on a
    // panel is the panel's, which is what WantCaptureMouse reports.
    const bool lookingWithRightButton =
        linearwinGetMouseButton(window, LINEARWIN_MOUSE_BUTTON_RIGHT) == LINEARWIN_PRESS &&
        !LinearUI::GetIO().WantCaptureMouse;
    const bool capture = inGame && !escapeMenuOpen && !playerIsDead &&
                         (shiftLockEnabled || lookingWithRightButton);
    if (capture == isCursorLocked) return;

    isCursorLocked = capture;
    linearwinSetInputMode(window, LINEARWIN_CURSOR,
                        capture ? LINEARWIN_CURSOR_DISABLED : LINEARWIN_CURSOR_NORMAL);
    if (capture) {
        // A fresh capture starts from wherever the cursor is, so the first movement
        // after it is not read as a jump across the screen.
        firstMouse = true;
    }
}

void setShiftLockEnabled(bool enabled) {
    shiftLockEnabled = enabled;
    applyCursorCapture();
}

void closeEscapeMenu() {
    escapeMenuOpen = false;
    escapeMenuTab = ESCAPE_TAB_PEOPLE;
    menuStatus.clear();
    applyCursorCapture();
}

void resetClientSettings() {
    camera.MouseSensitivity = SENSITIVITY;
    camera.Zoom = ZOOM;
    invertMouseY = false;
    showChatHud = true;
    showPlayerListHud = true;
    showDebugGui = false;
    setShiftLockEnabled(false);
}

void renderEscapeMenu(std::deque<Part>& parts, PhysicsWorld& physicsWorld, float uiScale) {
    if (!escapeMenuOpen) return;

    const linear::ui::theme::Colors& palette = linear::ui::theme::colors();
    const LinearVec2 display = LinearUI::GetIO().DisplaySize;

    LinearUI::SetNextWindowPos(LinearVec2(0.0f, 0.0f), LinearUICond_Always);
    LinearUI::SetNextWindowSize(display, LinearUICond_Always);
    LinearUI::PushStyleVar(LinearUIStyleVar_WindowPadding, LinearVec2(0.0f, 0.0f));
    LinearUI::PushStyleColor(LinearUICol_WindowBg, linear::ui::theme::overlay(0.72f));
    LinearUI::Begin("EscapeMenuBackdrop", nullptr,
                 LinearUIWindowFlags_NoDecoration | LinearUIWindowFlags_NoSavedSettings |
                 LinearUIWindowFlags_NoMove | LinearUIWindowFlags_NoNav |
                 LinearUIWindowFlags_NoFocusOnAppearing | LinearUIWindowFlags_NoBringToFrontOnFocus);
    LinearUI::End();
    LinearUI::PopStyleColor();
    LinearUI::PopStyleVar();

    const float panelWidth =
        std::min(display.x - UiScale::Px(40.0f, uiScale), UiScale::Px(680.0f, uiScale));
    const float panelHeight =
        std::min(display.y - UiScale::Px(40.0f, uiScale), UiScale::Px(520.0f, uiScale));
    LinearUI::SetNextWindowPos(
        LinearVec2((display.x - panelWidth) * 0.5f, (display.y - panelHeight) * 0.5f),
        LinearUICond_Always);
    LinearUI::SetNextWindowSize(LinearVec2(panelWidth, panelHeight), LinearUICond_Always);

    LinearUI::PushStyleColor(LinearUICol_WindowBg, chrome::plateFill());
    if (!LinearUI::Begin("EscapeMenu", nullptr, overlayFlags())) {
        LinearUI::End();
        LinearUI::PopStyleColor();
        return;
    }
    chrome::windowPlate(LinearUI::GetWindowDrawList(), chrome::Edge::None);

    // The pages stack in a rail down the left side, the way a tool's palette does:
    // the page names are a list to be scanned, not a bar to be read across, and a
    // rail leaves the width under it for the list itself.
    const float footerHeight = UiScale::Px(46.0f, uiScale);
    const float bodyHeight = LinearUI::GetContentRegionAvail().y - footerHeight;
    const float railWidth = UiScale::Px(148.0f, uiScale);
    const float railItemHeight = UiScale::Px(38.0f, uiScale);

    const LinearVec2 railOrigin = LinearUI::GetCursorScreenPos();
    LinearUI::BeginChild("EscapeRail", LinearVec2(railWidth, bodyHeight), false);
    LinearUI::PushStyleVar(LinearUIStyleVar_ItemSpacing, LinearVec2(0.0f, 0.0f));
    struct TabSpec {
        const char* label;
        EscapeMenuTab tab;
        MenuIcon icon;
    };
    const TabSpec tabs[] = {
        {"People", ESCAPE_TAB_PEOPLE, MENU_ICON_PEOPLE},
        {"Settings", ESCAPE_TAB_SETTINGS, MENU_ICON_SETTINGS},
        {"Report", ESCAPE_TAB_REPORT, MENU_ICON_REPORT},
        {"Help", ESCAPE_TAB_HELP, MENU_ICON_HELP},
    };
    for (const TabSpec& spec : tabs) {
        if (railItem(spec.label, spec.tab, spec.icon, railWidth, railItemHeight, uiScale)) {
            if (escapeMenuTab != spec.tab) menuStatus.clear();
            escapeMenuTab = spec.tab;
        }
    }
    LinearUI::PopStyleVar();
    LinearUI::EndChild();
    // The rail's own edge is the line the page starts from, drawn in the parent
    // so a page that scrolls cannot take it with it.
    LinearUI::GetWindowDrawList()->AddLine(
        LinearVec2(railOrigin.x + railWidth, railOrigin.y),
        LinearVec2(railOrigin.x + railWidth, railOrigin.y + bodyHeight),
        packedColor(palette.border), chrome::kOutline);

    LinearUI::SameLine();
    LinearUI::BeginChild("EscapePage", LinearVec2(0, bodyHeight), false);

    if (escapeMenuTab == ESCAPE_TAB_PEOPLE) {
        const float inviteHeight = UiScale::Px(40.0f, uiScale);
        if (chrome::button("Copy invite link", LinearVec2(-1, inviteHeight),
                           chrome::Tone::Quiet)) {
            // The game's page is the invitation: opening it starts a server and
            // hands the friend a client, so there is nothing else to send.
            const std::string link =
                linear::client_menu::inviteUrl(automaticWebServerUrl(), launchGameId);
            if (link.empty()) {
                setMenuStatus("This session has no game page to invite anyone to.", true);
            } else {
                LinearUI::SetClipboardText(link.c_str());
                setMenuStatus("Invite link copied: " + link);
            }
        }
        LinearUI::Spacing();
        statusLine();

        LinearUI::BeginChild("EscapePeople", LinearVec2(0, 0), false);
        drawPeopleRows(uiScale);
        LinearUI::EndChild();
    } else if (escapeMenuTab == ESCAPE_TAB_SETTINGS) {
        LinearUI::TextUnformatted("Controls");
        bool shiftLockValue = shiftLockEnabled;
        if (LinearUI::Checkbox("Shift lock", &shiftLockValue)) {
            setShiftLockEnabled(shiftLockValue);
        }
        note("Locks the mouse to the centre and keeps the character facing the camera.");

        LinearUI::Spacing();
        LinearUI::TextUnformatted("Mouse");
        LinearUI::SetNextItemWidth(-1.0f);
        LinearUI::SliderFloat("##mouseSensitivity", &camera.MouseSensitivity, 0.02f, 0.50f,
                              "Sensitivity %.2f");
        LinearUI::Checkbox("Invert mouse Y", &invertMouseY);

        LinearUI::SetNextItemWidth(-1.0f);
        LinearUI::SliderFloat("##fieldOfView", &camera.Zoom, 30.0f, 90.0f, "Field of view %.0f");

        LinearUI::Spacing();
        LinearUI::TextUnformatted("Interface");
        LinearUI::Checkbox("Show chat", &showChatHud);
        LinearUI::Checkbox("Show player list", &showPlayerListHud);
        LinearUI::Checkbox("Debug overlay", &showDebugGui);

        LinearUI::Spacing();
        if (chrome::button("Reset to defaults", LinearVec2(-1, UiScale::Px(34.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            resetClientSettings();
        }
    } else if (escapeMenuTab == ESCAPE_TAB_REPORT) {
        LinearUI::TextUnformatted("What to report");
        if (LinearUI::RadioButton("This game", reportTargetKind == 0)) {
            setReportTarget(std::string());
        }
        LinearUI::SameLine();
        if (LinearUI::RadioButton("A player", reportTargetKind == 1)) {
            reportTargetKind = 1;
            reportTargetName = reportTargetInput;
        }
        if (reportTargetKind == 1) {
            LinearUI::SetNextItemWidth(-1.0f);
            if (LinearUI::InputText("##reportTarget", reportTargetInput,
                                  sizeof(reportTargetInput))) {
                reportTargetName = reportTargetInput;
            }
            note("The account name, spelled the way the site has it. Reporting a player from "
                 "the People page fills this in for you.");
        } else if (launchGameId > 0) {
            LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
            LinearUI::Text("Game %d", launchGameId);
            LinearUI::PopStyleColor();
        } else {
            LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
            LinearUI::TextUnformatted("This session");
            LinearUI::PopStyleColor();
        }

        LinearUI::Spacing();
        LinearUI::TextUnformatted("What happened");
        LinearUI::InputTextMultiline("##reportReason", reportReason, sizeof(reportReason),
                                   LinearVec2(-1, UiScale::Px(96.0f, uiScale)));
        note("A moderator reads every report. Say what happened and where, in a sentence or "
             "two.");

        const bool signedIn = std::strlen(authToken) > 0;
        const bool ready = signedIn && std::strlen(reportReason) >= 3 &&
                           (reportTargetKind != 1 || std::strlen(reportTargetInput) > 0);
        if (!ready) LinearUI::BeginDisabled();
        if (chrome::button("Send report", LinearVec2(-1, UiScale::Px(36.0f, uiScale)),
                           chrome::Tone::Primary)) {
            sendReport();
        }
        if (!ready) LinearUI::EndDisabled();
        if (!signedIn) {
            LinearUI::PushStyleColor(LinearUICol_Text, palette.warning);
            LinearUI::PushTextWrapPos(LinearUI::GetCursorPosX() +
                                      LinearUI::GetContentRegionAvail().x);
            LinearUI::TextWrapped("Sign in to send a report: the site has to know who reported "
                                  "it.");
            LinearUI::PopTextWrapPos();
            LinearUI::PopStyleColor();
        }
        statusLine();
    } else {
        LinearUI::TextUnformatted("Keys");
        // Two columns of words rather than two blocks of text: the key and what it
        // does have to line up, or the eye reads it as prose.
        const char* keys[][2] = {
            {"W A S D", "move"},
            {"Space", "jump"},
            {"Shift", "sprint, or lock the camera with shift lock on"},
            {"E", "get into or out of a car"},
            {"F3", "debug overlay"},
            {"Esc", "this menu, and back to the game"},
        };
        for (const auto& entry : keys) {
            LinearUI::TextUnformatted(entry[0]);
            LinearUI::SameLine(UiScale::Px(96.0f, uiScale));
            LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
            LinearUI::TextUnformatted(entry[1]);
            LinearUI::PopStyleColor();
        }

        LinearUI::Spacing();
        LinearUI::TextUnformatted("The site");
        note("Your profile, your friends and every published game live on the website, and the "
             "buttons in this menu ask that site to do the work.");
        if (chrome::button("Open the website", LinearVec2(-1, UiScale::Px(32.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            Auth::openBrowser(automaticWebServerUrl() + "/games");
        }
        if (chrome::button("Open my profile", LinearVec2(-1, UiScale::Px(32.0f, uiScale)),
                           chrome::Tone::Quiet)) {
            // The bare page is the signed-in account's own profile; the site
            // rewrites the address to the one with the id once it has loaded.
            Auth::openBrowser(automaticWebServerUrl() + "/profile");
        }
    }
    LinearUI::EndChild();

    std::string sessionLine =
        launchGameId > 0
            ? "Game " + std::to_string(launchGameId) + (currentState == ONLINE ? ", online"
                                                                             : ", offline")
            : std::string(currentState == ONLINE ? "Online session" : "Offline session");
    LinearUI::PushStyleColor(LinearUICol_Text, palette.muted);
    LinearUI::TextUnformatted(sessionLine.c_str());
    LinearUI::PopStyleColor();
    LinearUI::SameLine();

    // The two actions that must stay one click away sit at the right edge, so the
    // eye finds them in the same place on every page. Resume is the one filled
    // button in the menu; leaving is outlined in the error ink, because it is the
    // action that ends the session and not the one the eye should land on first.
    const float buttonHeight = UiScale::Px(30.0f, uiScale);
    const float resumeWidth = UiScale::Px(96.0f, uiScale);
    const float leaveWidth = UiScale::Px(104.0f, uiScale);
    const float buttonGap = UiScale::Px(8.0f, uiScale);
    const float available = LinearUI::GetContentRegionAvail().x;
    const float needed = resumeWidth + buttonGap + leaveWidth;
    if (available > needed) {
        LinearUI::SetCursorPosX(LinearUI::GetCursorPosX() + available - needed);
    }
    if (chrome::button("Resume", LinearVec2(resumeWidth, buttonHeight), chrome::Tone::Primary)) {
        closeEscapeMenu();
    }
    LinearUI::SameLine();
    if (chrome::button("Leave game", LinearVec2(leaveWidth, buttonHeight),
                       chrome::Tone::Danger)) {
        LinearUI::End();
        LinearUI::PopStyleColor();
        leaveCurrentGame(parts, physicsWorld);
        return;
    }

    LinearUI::End();
    LinearUI::PopStyleColor();
}
