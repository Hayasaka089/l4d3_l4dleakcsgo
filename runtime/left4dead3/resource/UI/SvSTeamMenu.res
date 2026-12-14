"Resource/UI/SvSTeamMenu.res"
{
"team" { "ControlName" "CTeamMenu" "fieldName" "team" "xpos" "0" "ypos" "0" "wide" "f0" "tall" "f0" "visible" "1" "enabled" "1" "PaintBackgroundType" "0" }
"BackgroundFill" { "ControlName" "ImagePanel" "fieldName" "BackgroundFill" "xpos" "c-205" "ypos" "c-185" "wide" "410" "tall" "370" "fillcolor" "0 0 0 225" "visible" "1" "enabled" "1" }
"Title" { "ControlName" "Label" "fieldName" "Title" "xpos" "c-190" "ypos" "c-177" "wide" "380" "tall" "25" "font" "Default" "labelText" "SELECT FACTION" "textAlignment" "center" "visible" "1" "enabled" "1" }
"RedModel"
{
"ControlName" "CModelPanel"
"fieldName" "RedModel"
"xpos" "c-190"
"ypos" "c-146"
"wide" "180"
"tall" "230"
"visible" "1"
"enabled" "1"
"PaintBackground" "0"
"fov" "35"
"start_framed" "1"
"model"
{
"modelname" "models/survivors/survivor_mechanic.mdl"
"angles_y" "165"
"frame_origin_x" "0"
"frame_origin_y" "0"
"frame_origin_z" "0"
"animation" { "name" "calm" "activity" "ACT_IDLE_CALM_PISTOL" "default" "1" }
}
}
"RedButton" { "ControlName" "Button" "fieldName" "RedButton" "xpos" "c-190" "ypos" "c88" "wide" "180" "tall" "30" "labelText" "RED" "command" "red" "font" "Default" "textAlignment" "center" "fgcolor_override" "240 100 100 255" "visible" "1" "enabled" "1" }
"RedCount" { "ControlName" "Label" "fieldName" "RedCount" "xpos" "c-190" "ypos" "c120" "wide" "180" "tall" "19" "labelText" "0 / 4" "font" "DefaultSmall" "textAlignment" "center" "visible" "1" "enabled" "1" }
"BlueModel"
{
"ControlName" "CModelPanel"
"fieldName" "BlueModel"
"xpos" "c10"
"ypos" "c-146"
"wide" "180"
"tall" "230"
"visible" "1"
"enabled" "1"
"PaintBackground" "0"
"fov" "35"
"start_framed" "1"
"model"
{
"modelname" "models/survivors/survivor_gambler.mdl"
"angles_y" "195"
"frame_origin_x" "0"
"frame_origin_y" "0"
"frame_origin_z" "0"
"animation" { "name" "calm" "activity" "ACT_IDLE_CALM_PISTOL" "default" "1" }
}
}
"BlueButton" { "ControlName" "Button" "fieldName" "BlueButton" "xpos" "c10" "ypos" "c88" "wide" "180" "tall" "30" "labelText" "BLUE" "command" "blue" "font" "Default" "textAlignment" "center" "fgcolor_override" "115 180 255 255" "visible" "1" "enabled" "1" }
"BlueCount" { "ControlName" "Label" "fieldName" "BlueCount" "xpos" "c10" "ypos" "c120" "wide" "180" "tall" "19" "labelText" "0 / 4" "font" "DefaultSmall" "textAlignment" "center" "visible" "1" "enabled" "1" }
"Spectate" { "ControlName" "Button" "fieldName" "Spectate" "xpos" "c-190" "ypos" "c145" "wide" "180" "tall" "28" "labelText" "SPECTATE" "command" "spectate" "visible" "1" "enabled" "1" }
"Cancel" { "ControlName" "Button" "fieldName" "Cancel" "xpos" "c10" "ypos" "c145" "wide" "180" "tall" "28" "labelText" "CANCEL" "command" "cancel" "visible" "1" "enabled" "1" }
}
