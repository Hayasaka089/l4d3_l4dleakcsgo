"Resource/UI/L4D360UI/dropdownadvancedproximityvoice.res"
{
 "PnlBackground" { "ControlName" "Panel" "wide" "245" "tall" "65" "paintbackground" "1" "paintborder" "1" }
 "Btn0" { "ControlName" "L4D360HybridButton" "fieldName" "Btn0" "xpos" "0" "ypos" "0" "wide" "239" "tall" "20" "visible" "1" "enabled" "1" "navUp" "Btn2" "navDown" "Btn1" "labelText" "#L4D360UI_LobbyAdvanced_VoiceNormal" "style" "FlyoutMenuButton" "command" "ProximityVoiceDisabled" "OnlyActiveUser" "1" }
 "Btn1" { "ControlName" "L4D360HybridButton" "fieldName" "Btn1" "xpos" "0" "ypos" "20" "wide" "239" "tall" "20" "visible" "1" "enabled" "1" "navUp" "Btn0" "navDown" "Btn2" "labelText" "#L4D360UI_LobbyAdvanced_VoiceNoDead" "style" "FlyoutMenuButton" "command" "ProximityVoiceEnabled" "OnlyActiveUser" "1" }
 "Btn2" { "ControlName" "L4D360HybridButton" "fieldName" "Btn2" "xpos" "0" "ypos" "40" "wide" "239" "tall" "20" "visible" "1" "enabled" "1" "navUp" "Btn1" "navDown" "Btn0" "labelText" "#L4D360UI_LobbyAdvanced_VoiceDeadEcho" "style" "FlyoutMenuButton" "command" "ProximityVoiceDeadEcho" "OnlyActiveUser" "1" }
 "BtnAny" { "ControlName" "L4D360HybridButton" "fieldName" "BtnAny" "xpos" "0" "ypos" "0" "wide" "239" "tall" "20" "visible" "0" "enabled" "1" "labelText" "#L4D360UI_AdvancedFilters_Any" "style" "FlyoutMenuButton" "command" "ProximityVoiceAny" "navDown" "Btn0" "navUp" "Btn2" "OnlyActiveUser" "1" }
}
