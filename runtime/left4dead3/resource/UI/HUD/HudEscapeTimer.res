"Resource/UI/HUD/HudEscapeTimer.res"
{
    "xpos" "c-92"
    "ypos" "16"
    "wide" "184"
    "tall" "42"
    "visible" "1"
    // Only the time box from HudSurvivalTimer.res; no medal/clock/goal controls.
    "CurrentTimeBackground"
    {
        "ControlName" "ScalableImagePanel"
        "fieldName" "CurrentTimeBackground"
        "xpos" "2"
        "ypos" "0"
        "wide" "180"
        "tall" "42"
        "visible" "1"
        "enabled" "1"
        "image" "../vgui/hud/ScalablePanel_bgMidGrey_glow"
        "scaleImage" "1"
        "zpos" "-1"
        "src_corner_height" "16"
        "src_corner_width" "16"
        "draw_corner_width" "8"
        "draw_corner_height" "8"
    }
    "CurrentTimeDigits"
    {
        "ControlName" "Label"
        "fieldName" "CurrentTimeDigits"
        "xpos" "25"
        "ypos" "7"
        "wide" "150"
        "tall" "28"
        "visible" "1"
        "labelText" "00:00.00"
        "textAlignment" "west"
        "font" "SurvivalNumbers"
        "zpos" "1"
    }
}

