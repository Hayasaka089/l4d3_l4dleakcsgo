#ifndef LOCAL_HEALTH_LAYOUT_H
#define LOCAL_HEALTH_LAYOUT_H

// Pixel layout shared by the health controls and their viewport regression checks.
namespace LocalHealthLayout
{
struct Layout
{
    float scale;
    int width, height, margin, gap;
    int Pixels(int value) const { return int(value * scale + 0.5f); }
};

inline int TeammateLimit(int localPlayers)
{
    return localPlayers >= 4 ? 0 : localPlayers == 3 ? 1 : 3;
}

inline bool ShowTeammate(int localPlayers, bool isLocal)
{
    return TeammateLimit(localPlayers) > 0 && (localPlayers < 3 || !isLocal);
}

inline Layout Compute(int viewportWidth, int viewportHeight, int localPlayers)
{
    const int cards = 1 + TeammateLimit(localPlayers);
    Layout result;
    result.scale = viewportHeight / 360.0f;
    if (result.scale > 1.25f) result.scale = 1.25f;
    // Leave room for rounding each card, gap and margin to whole pixels.
    const int availableWidth = viewportWidth > cards + 1 ? viewportWidth - cards - 1 : 0;
    const float widthScale = availableWidth / float(cards * 160 + (cards + 1) * 8);
    if (result.scale > widthScale) result.scale = widthScale;
    result.width = result.Pixels(160);
    result.height = result.Pixels(80);
    result.margin = result.Pixels(8);
    result.gap = result.Pixels(8);
    return result;
}
}
#endif
