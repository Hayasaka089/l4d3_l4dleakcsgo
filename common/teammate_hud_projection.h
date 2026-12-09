#ifndef TEAMMATE_HUD_PROJECTION_H
#define TEAMMATE_HUD_PROJECTION_H
// Pure layout math. Card interiors stay in the coordinate system authored by the HUD mod.
namespace TeammateHudProjection
{
struct Bounds { int x, y, width, height; };
struct Row { float scale; int width, top, bottom; };
inline Bounds VisibleBounds( Bounds card, int viewportHeight )
{
    int bottom = card.y + card.height;
    if ( bottom > viewportHeight ) bottom = viewportHeight;
    if ( card.y < 0 ) card.y = 0;
    card.height = bottom > card.y ? bottom - card.y : 0;
    return card;
}
inline Row FitRow( const Bounds *cards, int count, int gap, int available )
{
    Row row = { 1.0f, 0, 0, 0 };
    if ( !cards || count <= 0 ) return row;
    row.top = cards[0].y;
    row.bottom = cards[0].y + cards[0].height;
    for ( int i = 0; i < count; ++i )
    {
        row.width += cards[i].width > 0 ? cards[i].width : 1;
        if ( i ) row.width += gap;
        if ( cards[i].y < row.top ) row.top = cards[i].y;
        if ( cards[i].y + cards[i].height > row.bottom ) row.bottom = cards[i].y + cards[i].height;
    }
    if ( row.width < 1 ) row.width = 1;
    if ( available < 1 ) available = 1;
    if ( row.width > available ) row.scale = available / float( row.width );
    return row;
}
inline float Translation( float source, float target, float scale )
{
    return target - source * scale;
}
}
#endif
