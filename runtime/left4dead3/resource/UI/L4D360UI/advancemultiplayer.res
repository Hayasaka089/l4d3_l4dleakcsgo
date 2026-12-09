"Resource/UI/L4D360UI/AdvanceMultiplayer.res"
{

 "AdvanceMultiplayer"
 {
  "ControlName" "Frame"
  "fieldName" "AdvanceMultiplayer"
  "xpos" "0"
  "ypos" "0"
  "wide" "f0"
  "tall" "480"
  "visible" "1"
  "enabled" "1"
 }

 "SldRed"
 {
  "ControlName" "SliderControl"
  "fieldName" "SldRed"
  "labelText" "#L4D360UI_MP_Red"
  "font" "DefaultBold"
  "xpos" "c-270"
  "ypos" "100"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "minValue" "0"
  "maxValue" "255"
  "stepSize" "1"
  "conCommand" "cl_crosshair_red"
  "navUp" "BtnDone"
  "navDown" "SldGreen"
 
 "BtnDropButton"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnDropButton"
  "xpos" "0"
  "ypos" "0"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "labelText" ""
  "tooltiptext" "#L4D360UI_MP_Preview"
  "style" "DefaultButton"
  "command" ""
  "usablePlayerIndex" "nobody"
 }
 "BtnValue"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnValue"
  "xpos" "295"
  "ypos" "0"
  "wide" "32"
  "tall" "20"
  "style" "SmallButton"
  "labelText" ""
  "usablePlayerIndex" "nobody"
 }
 }

 "SldGreen"
 {
  "ControlName" "SliderControl"
  "fieldName" "SldGreen"
  "labelText" "#L4D360UI_MP_Green"
  "font" "DefaultBold"
  "xpos" "c-270"
  "ypos" "128"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "minValue" "0"
  "maxValue" "255"
  "stepSize" "1"
  "conCommand" "cl_crosshair_green"
  "navUp" "SldRed"
  "navDown" "SldBlue"
 
 "BtnDropButton"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnDropButton"
  "xpos" "0"
  "ypos" "0"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "labelText" ""
  "tooltiptext" "#L4D360UI_MP_Preview"
  "style" "DefaultButton"
  "command" ""
  "usablePlayerIndex" "nobody"
 }
 "BtnValue"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnValue"
  "xpos" "295"
  "ypos" "0"
  "wide" "32"
  "tall" "20"
  "style" "SmallButton"
  "labelText" ""
  "usablePlayerIndex" "nobody"
 }
 }

 "SldBlue"
 {
  "ControlName" "SliderControl"
  "fieldName" "SldBlue"
  "labelText" "#L4D360UI_MP_Blue"
  "font" "DefaultBold"
  "xpos" "c-270"
  "ypos" "156"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "minValue" "0"
  "maxValue" "255"
  "stepSize" "1"
  "conCommand" "cl_crosshair_blue"
  "navUp" "SldGreen"
  "navDown" "SldAlpha"
 
 "BtnDropButton"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnDropButton"
  "xpos" "0"
  "ypos" "0"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "labelText" ""
  "tooltiptext" "#L4D360UI_MP_Preview"
  "style" "DefaultButton"
  "command" ""
  "usablePlayerIndex" "nobody"
 }
 "BtnValue"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnValue"
  "xpos" "295"
  "ypos" "0"
  "wide" "32"
  "tall" "20"
  "style" "SmallButton"
  "labelText" ""
  "usablePlayerIndex" "nobody"
 }
 }

 "SldAlpha"
 {
  "ControlName" "SliderControl"
  "fieldName" "SldAlpha"
  "labelText" "#L4D360UI_MP_Alpha"
  "font" "DefaultBold"
  "xpos" "c-270"
  "ypos" "184"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "minValue" "0"
  "maxValue" "255"
  "stepSize" "1"
  "conCommand" "cl_crosshair_alpha"
  "navUp" "SldBlue"
  "navDown" "SldThickness"
 
 "BtnDropButton"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnDropButton"
  "xpos" "0"
  "ypos" "0"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "labelText" ""
  "tooltiptext" "#L4D360UI_MP_Preview"
  "style" "DefaultButton"
  "command" ""
  "usablePlayerIndex" "nobody"
 }
 "BtnValue"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnValue"
  "xpos" "295"
  "ypos" "0"
  "wide" "32"
  "tall" "20"
  "style" "SmallButton"
  "labelText" ""
  "usablePlayerIndex" "nobody"
 }
 }

 "SldThickness"
 {
  "ControlName" "SliderControl"
  "fieldName" "SldThickness"
  "labelText" "#L4D360UI_MP_Thickness"
  "font" "DefaultBold"
  "xpos" "c-270"
  "ypos" "212"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "minValue" "1"
  "maxValue" "5"
  "stepSize" "1"
  "conCommand" "cl_crosshair_thickness"
  "navUp" "SldAlpha"
  "navDown" "DrpDynamic"
 
 "BtnDropButton"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnDropButton"
  "xpos" "0"
  "ypos" "0"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "labelText" ""
  "tooltiptext" "#L4D360UI_MP_Preview"
  "style" "DefaultButton"
  "command" ""
  "usablePlayerIndex" "nobody"
 }
 "BtnValue"
 {
  "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
  "fieldName" "BtnValue"
  "xpos" "295"
  "ypos" "0"
  "wide" "32"
  "tall" "20"
  "style" "SmallButton"
  "labelText" ""
  "usablePlayerIndex" "nobody"
 }
 }

 "CrosshairPreview"
 {
  "ControlName" "MultiplayerCrosshairPreview"
  "fieldName" "CrosshairPreview"
  "xpos" "c50"
  "ypos" "100"
  "wide" "220"
  "tall" "132"
  "visible" "1"
  "enabled" "1"
 }

 "LblPreview"
 {
  "ControlName" "Label"
  "fieldName" "LblPreview"
  "xpos" "c50"
  "ypos" "237"
  "wide" "220"
  "tall" "36"
  "visible" "1"
  "enabled" "1"
  "labelText" "#L4D360UI_MP_Preview"
  "font" "Default"
  "fgcolor" "200 200 200 255"
  "wrap" "1"
 }

 "DrpDynamic"
 {
  "ControlName" "DropDownMenu"
  "fieldName" "DrpDynamic"
  "xpos" "c-270"
  "ypos" "274"
  "wide" "290"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "navUp" "SldThickness"
  "navDown" "BtnFilters"
  "navRight" "BtnFilters"
  "BtnDropButton"
  {
   "ControlName" "L4D360HybridButton"
  "AllCaps" "1"
   "fieldName" "BtnDropButton"
   "xpos" "0"
   "ypos" "0"
   "wide" "290"
   "tall" "20"
   "labelText" "#L4D360UI_MP_Dynamic"
   "tooltiptext" "#L4D360UI_MP_Preview"
   "disabled_tooltiptext" "#L4D360UI_MP_Preview"
   "style" "DropDownButton"
   "AllCaps" "1"
   "command" "FlmDynamic"
   "ActivationType" "1"
   "OnlyActiveUser" "1"
  }
 }
 "FlmDynamic"
 {
  "ControlName" "FlyoutMenu"
  "fieldName" "FlmDynamic"
  "visible" "0"
  "wide" "0"
  "tall" "0"
  "zpos" "4"
  "InitialFocus" "BtnOff"
  "ResourceFile" "resource/UI/L4D360UI/dropdowndynamic.res"
  "OnlyActiveUser" "1"
 }





 "BtnFilters"
 {
  "ControlName" "L4D360HybridButton"
  "fieldName" "BtnFilters"
  "xpos" "c50"
  "ypos" "274"
  "wide" "220"
  "tall" "20"
  "visible" "1"
  "enabled" "1"
  "labelText" "#L4D360UI_MP_Filters"
  "tooltiptext" "#L4D360UI_MP_FiltersHint"
  "AllCaps" "1"
  "style" "DefaultButton"
  "command" "OpenFilters"
  "navUp" "DrpDynamic"
  "navDown" "DrpFirstPersonLegs"
  "navLeft" "DrpDynamic"
  "OnlyActiveUser" "1"
 }

 "DrpFirstPersonLegs" { "ControlName" "DropDownMenu" "fieldName" "DrpFirstPersonLegs" "xpos" "c-270" "ypos" "296" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "BtnFilters" "navDown" "DrpCasterCamera"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_FirstPersonLegs" "tooltiptext" "#L4D360UI_MP_FirstPersonLegs" "AllCaps" "1" "style" "DropDownButton" "command" "FlmFirstPersonLegs" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmFirstPersonLegs" { "ControlName" "FlyoutMenu" "fieldName" "FlmFirstPersonLegs" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdownfirstpersonlegs.res" "OnlyActiveUser" "1" }
 "DrpCasterCamera" { "ControlName" "DropDownMenu" "fieldName" "DrpCasterCamera" "xpos" "c-270" "ypos" "318" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpFirstPersonLegs" "navDown" "DrpAutoRecord"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_CasterCamera" "tooltiptext" "#L4D360UI_MP_CasterCamera" "AllCaps" "1" "style" "DropDownButton" "command" "FlmCasterCamera" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmCasterCamera" { "ControlName" "FlyoutMenu" "fieldName" "FlmCasterCamera" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdowncastercamera.res" "OnlyActiveUser" "1" }
 "DrpAutoRecord" { "ControlName" "DropDownMenu" "fieldName" "DrpAutoRecord" "xpos" "c-270" "ypos" "340" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpCasterCamera" "navDown" "DrpStreamerMode"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_AutoRecord" "tooltiptext" "#L4D360UI_MP_AutoRecord" "AllCaps" "1" "style" "DropDownButton" "command" "FlmAutoRecord" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmAutoRecord" { "ControlName" "FlyoutMenu" "fieldName" "FlmAutoRecord" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdownautorecord.res" "OnlyActiveUser" "1" }
 "DrpStreamerMode" { "ControlName" "DropDownMenu" "fieldName" "DrpStreamerMode" "xpos" "c-270" "ypos" "362" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpAutoRecord" "navDown" "DrpWeaponHand"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_StreamerMode" "tooltiptext" "#L4D360UI_MP_StreamerMode" "AllCaps" "1" "style" "DropDownButton" "command" "FlmStreamerMode" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmStreamerMode" { "ControlName" "FlyoutMenu" "fieldName" "FlmStreamerMode" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdownstreamermode.res" "OnlyActiveUser" "1" }
 "DrpWeaponHand" { "ControlName" "DropDownMenu" "fieldName" "DrpWeaponHand" "xpos" "c-270" "ypos" "384" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpStreamerMode" "navDown" "DrpViewmodelSway"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_WeaponHand" "tooltiptext" "#L4D360UI_MP_WeaponHand" "AllCaps" "1" "style" "DropDownButton" "command" "FlmWeaponHand" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmWeaponHand" { "ControlName" "FlyoutMenu" "fieldName" "FlmWeaponHand" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdownweaponhand.res" "OnlyActiveUser" "1" }
 "DrpViewmodelSway" { "ControlName" "DropDownMenu" "fieldName" "DrpViewmodelSway" "xpos" "c-270" "ypos" "406" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpWeaponHand" "navDown" "DrpDiscordPresence"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D360UI_MP_ViewmodelSway" "tooltiptext" "#L4D360UI_MP_ViewmodelSway" "AllCaps" "1" "style" "DropDownButton" "command" "FlmViewmodelSway" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmViewmodelSway" { "ControlName" "FlyoutMenu" "fieldName" "FlmViewmodelSway" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdownviewmodelsway.res" "OnlyActiveUser" "1" }
 "DrpDiscordPresence" { "ControlName" "DropDownMenu" "fieldName" "DrpDiscordPresence" "xpos" "c-270" "ypos" "428" "wide" "540" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpViewmodelSway" "navDown" "BtnDone"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "540" "tall" "20" "labelText" "#L4D3_Discord_ShowActivity" "tooltiptext" "#L4D3_Discord_ShowActivityHint" "AllCaps" "1" "style" "DropDownButton" "command" "FlmDiscordPresence" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmDiscordPresence" { "ControlName" "FlyoutMenu" "fieldName" "FlmDiscordPresence" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "BtnOn" "ResourceFile" "resource/UI/L4D360UI/dropdowndiscordpresence.res" "OnlyActiveUser" "1" }
 "BtnDone" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDone" "xpos" "c-270" "ypos" "454" "wide" "220" "tall" "18" "visible" "1" "enabled" "1" "labelText" "#L4D360UI_Done" "tooltiptext" "#L4D360UI_Controller_Done" "AllCaps" "1" "style" "RedButton" "command" "Back" "navUp" "DrpDiscordPresence" "navDown" "SldRed" "OnlyActiveUser" "1" }
}
