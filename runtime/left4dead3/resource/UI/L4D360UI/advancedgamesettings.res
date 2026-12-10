"Resource/UI/L4D360UI/AdvancedGameSettings.res"
{
 "AdvancedGameSettings" { "ControlName" "Frame" "fieldName" "AdvancedGameSettings" "xpos" "0" "ypos" "0" "wide" "f0" "tall" "360"
 }
 "DrpSurvivorRagdolls" { "ControlName" "DropDownMenu" "fieldName" "DrpSurvivorRagdolls" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpCategory" "navDown" "DrpSurvivorSwim"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_Ragdolls" "style" "DropDownButton" "AllCaps" "0" "command" "FlmSurvivorRagdolls" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmSurvivorRagdolls" { "ControlName" "FlyoutMenu" "fieldName" "FlmSurvivorRagdolls" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedsurvivorragdolls.res" "OnlyActiveUser" "1"
 }
 "DrpRealisticRagdolls" { "ControlName" "DropDownMenu" "fieldName" "DrpRealisticRagdolls" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpCategory" "navDown" "DrpSurvivorSwim"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_RealisticRagdolls" "style" "DropDownButton" "AllCaps" "0" "command" "FlmRealisticRagdolls" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmRealisticRagdolls" { "ControlName" "FlyoutMenu" "fieldName" "FlmRealisticRagdolls" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedrealisticragdolls.res" "OnlyActiveUser" "1"
 }
 "DrpSurvivorSwim" { "ControlName" "DropDownMenu" "fieldName" "DrpSurvivorSwim" "xpos" "c-215" "ypos" "128" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpSurvivorRagdolls" "navDown" "DrpInfectedSwim"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_SurvivorSwim" "style" "DropDownButton" "AllCaps" "0" "command" "FlmSurvivorSwim" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmSurvivorSwim" { "ControlName" "FlyoutMenu" "fieldName" "FlmSurvivorSwim" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedsurvivorswim.res" "OnlyActiveUser" "1"
 }
 "DrpInfectedSwim" { "ControlName" "DropDownMenu" "fieldName" "DrpInfectedSwim" "xpos" "c-215" "ypos" "151" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpSurvivorSwim" "navDown" "DrpCSSWeapons"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_InfectedSwim" "style" "DropDownButton" "AllCaps" "0" "command" "FlmInfectedSwim" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmInfectedSwim" { "ControlName" "FlyoutMenu" "fieldName" "FlmInfectedSwim" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedinfectedswim.res" "OnlyActiveUser" "1"
 }
 "DrpCSSWeapons" { "ControlName" "DropDownMenu" "fieldName" "DrpCSSWeapons" "xpos" "c-215" "ypos" "174" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpInfectedSwim" "navDown" "DrpFriendlyFire"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_CSSWeapons" "style" "DropDownButton" "AllCaps" "0" "command" "FlmCSSWeapons" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmCSSWeapons" { "ControlName" "FlyoutMenu" "fieldName" "FlmCSSWeapons" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedcssweapons.res" "OnlyActiveUser" "1"
 }
 "DrpFriendlyFire" { "ControlName" "DropDownMenu" "fieldName" "DrpFriendlyFire" "xpos" "c-215" "ypos" "197" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpCSSWeapons" "navDown" "DrpSurvivorSet"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_FriendlyFire" "style" "DropDownButton" "AllCaps" "0" "command" "FlmFriendlyFire" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmFriendlyFire" { "ControlName" "FlyoutMenu" "fieldName" "FlmFriendlyFire" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedfriendlyfire.res" "OnlyActiveUser" "1"
 }
 "DrpSurvivorSet" { "ControlName" "DropDownMenu" "fieldName" "DrpSurvivorSet" "xpos" "c-215" "ypos" "220" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpFriendlyFire" "navDown" "DrpFillBots"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_SurvivorSet" "style" "DropDownButton" "AllCaps" "0" "command" "FlmSurvivorSet" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmSurvivorSet" { "ControlName" "FlyoutMenu" "fieldName" "FlmSurvivorSet" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedsurvivorset.res" "OnlyActiveUser" "1"
 }
 "DrpFillBots" { "ControlName" "DropDownMenu" "fieldName" "DrpFillBots" "xpos" "c-215" "ypos" "243" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "DrpSurvivorSet" "navDown" "BtnDefaults"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_FillBots" "style" "DropDownButton" "AllCaps" "0" "command" "FlmFillBots" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmFillBots" { "ControlName" "FlyoutMenu" "fieldName" "FlmFillBots" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedfillbots.res" "OnlyActiveUser" "1"
 }
 "DrpPassThrowables" { "ControlName" "DropDownMenu" "fieldName" "DrpPassThrowables" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpCategory" "navDown" "DrpAllowIncap"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_PassThrowables" "style" "DropDownButton" "AllCaps" "0" "command" "FlmPassThrowables" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmPassThrowables" { "ControlName" "FlyoutMenu" "fieldName" "FlmPassThrowables" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedpassthrowables.res" "OnlyActiveUser" "1"
 }
 "DrpAllowIncap" { "ControlName" "DropDownMenu" "fieldName" "DrpAllowIncap" "xpos" "c-215" "ypos" "128" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpPassThrowables" "navDown" "DrpAllowCrawling"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_AllowIncap" "style" "DropDownButton" "AllCaps" "0" "command" "FlmAllowIncap" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmAllowIncap" { "ControlName" "FlyoutMenu" "fieldName" "FlmAllowIncap" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedallowincap.res" "OnlyActiveUser" "1"
 }
 "DrpAllowCrawling" { "ControlName" "DropDownMenu" "fieldName" "DrpAllowCrawling" "xpos" "c-215" "ypos" "151" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpAllowIncap" "navDown" "DrpAllowLedge"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_AllowCrawling" "style" "DropDownButton" "AllCaps" "0" "command" "FlmAllowCrawling" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmAllowCrawling" { "ControlName" "FlyoutMenu" "fieldName" "FlmAllowCrawling" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedallowcrawling.res" "OnlyActiveUser" "1"
 }
 "DrpAllowLedge" { "ControlName" "DropDownMenu" "fieldName" "DrpAllowLedge" "xpos" "c-215" "ypos" "174" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpAllowCrawling" "navDown" "DrpLowHealthSlow"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_AllowLedge" "style" "DropDownButton" "AllCaps" "0" "command" "FlmAllowLedge" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmAllowLedge" { "ControlName" "FlyoutMenu" "fieldName" "FlmAllowLedge" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedallowledge.res" "OnlyActiveUser" "1"
 }
 "DrpLowHealthSlow" { "ControlName" "DropDownMenu" "fieldName" "DrpLowHealthSlow" "xpos" "c-215" "ypos" "197" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpAllowLedge" "navDown" "DrpAllowRescue"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_LowHealthSlow" "style" "DropDownButton" "AllCaps" "0" "command" "FlmLowHealthSlow" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmLowHealthSlow" { "ControlName" "FlyoutMenu" "fieldName" "FlmLowHealthSlow" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedlowhealthslow.res" "OnlyActiveUser" "1"
 }
 "DrpAllowRescue" { "ControlName" "DropDownMenu" "fieldName" "DrpAllowRescue" "xpos" "c-215" "ypos" "220" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpLowHealthSlow" "navDown" "DrpPermanentDeath"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_AllowRescue" "style" "DropDownButton" "AllCaps" "0" "command" "FlmAllowRescue" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmAllowRescue" { "ControlName" "FlyoutMenu" "fieldName" "FlmAllowRescue" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedallowrescue.res" "OnlyActiveUser" "1"
 }
 "DrpPermanentDeath" { "ControlName" "DropDownMenu" "fieldName" "DrpPermanentDeath" "xpos" "c-215" "ypos" "243" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpAllowRescue" "navDown" "BtnDefaults"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_PermanentDeath" "style" "DropDownButton" "AllCaps" "0" "command" "FlmPermanentDeath" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmPermanentDeath" { "ControlName" "FlyoutMenu" "fieldName" "FlmPermanentDeath" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedpermanentdeath.res" "OnlyActiveUser" "1"
 }
 "DrpVomitTeammates" { "ControlName" "DropDownMenu" "fieldName" "DrpVomitTeammates" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpCategory" "navDown" "DrpProximityVoice"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_VomitTeammates" "style" "DropDownButton" "AllCaps" "0" "command" "FlmVomitTeammates" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmVomitTeammates" { "ControlName" "FlyoutMenu" "fieldName" "FlmVomitTeammates" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedvomitteammates.res" "OnlyActiveUser" "1"
 }
 "DrpProximityVoice" { "ControlName" "DropDownMenu" "fieldName" "DrpProximityVoice" "xpos" "c-215" "ypos" "128" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpVomitTeammates" "navDown" "DrpVoiceMouth"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_ProximityVoice" "style" "DropDownButton" "AllCaps" "0" "command" "FlmProximityVoice" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmProximityVoice" { "ControlName" "FlyoutMenu" "fieldName" "FlmProximityVoice" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedproximityvoice.res" "OnlyActiveUser" "1"
 }
 "DrpVoiceMouth" { "ControlName" "DropDownMenu" "fieldName" "DrpVoiceMouth" "xpos" "c-215" "ypos" "151" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpProximityVoice" "navDown" "DrpSurvivorHitgroups"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_VoiceMouth" "style" "DropDownButton" "AllCaps" "0" "command" "FlmVoiceMouth" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmVoiceMouth" { "ControlName" "FlyoutMenu" "fieldName" "FlmVoiceMouth" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedvoicemouth.res" "OnlyActiveUser" "1"
 }
 "DrpSurvivorHitgroups" { "ControlName" "DropDownMenu" "fieldName" "DrpSurvivorHitgroups" "xpos" "c-215" "ypos" "174" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpVoiceMouth" "navDown" "DrpMagazineAmmo"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_SurvivorHitgroups" "style" "DropDownButton" "AllCaps" "0" "command" "FlmSurvivorHitgroups" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmSurvivorHitgroups" { "ControlName" "FlyoutMenu" "fieldName" "FlmSurvivorHitgroups" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedsurvivorhitgroups.res" "OnlyActiveUser" "1"
 }
 "DrpMagazineAmmo" { "ControlName" "DropDownMenu" "fieldName" "DrpMagazineAmmo" "xpos" "c-215" "ypos" "197" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpSurvivorHitgroups" "navDown" "DrpRealisticInjuries"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_MagazineAmmo" "style" "DropDownButton" "AllCaps" "0" "command" "FlmMagazineAmmo" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmMagazineAmmo" { "ControlName" "FlyoutMenu" "fieldName" "FlmMagazineAmmo" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedmagazineammo.res" "OnlyActiveUser" "1"
 }
 "DrpRealisticInjuries" { "ControlName" "DropDownMenu" "fieldName" "DrpRealisticInjuries" "xpos" "c-215" "ypos" "220" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpMagazineAmmo" "navDown" "DrpCampaignSlots"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_RealisticInjuries" "style" "DropDownButton" "AllCaps" "0" "command" "FlmRealisticInjuries" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmRealisticInjuries" { "ControlName" "FlyoutMenu" "fieldName" "FlmRealisticInjuries" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedrealisticinjuries.res" "OnlyActiveUser" "1"
 }
 "DrpCampaignSlots" { "ControlName" "DropDownMenu" "fieldName" "DrpCampaignSlots" "xpos" "c-215" "ypos" "243" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpRealisticInjuries" "navDown" "BtnDefaults"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_CampaignSlots" "style" "DropDownButton" "AllCaps" "0" "command" "FlmCampaignSlots" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmCampaignSlots" { "ControlName" "FlyoutMenu" "fieldName" "FlmCampaignSlots" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedcampaignslots.res" "OnlyActiveUser" "1"
 }
 "DrpTeamSlots" { "ControlName" "DropDownMenu" "fieldName" "DrpTeamSlots" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpCategory" "navDown" "DrpMods"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_TeamSlots" "style" "DropDownButton" "AllCaps" "0" "command" "FlmTeamSlots" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmTeamSlots" { "ControlName" "FlyoutMenu" "fieldName" "FlmTeamSlots" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedteamslots.res" "OnlyActiveUser" "1"
 }
 "DrpMods" { "ControlName" "DropDownMenu" "fieldName" "DrpMods" "xpos" "c-215" "ypos" "128" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpTeamSlots" "navDown" "BtnDefaults"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_Mods" "style" "DropDownButton" "AllCaps" "0" "command" "FlmMods" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmMods" { "ControlName" "FlyoutMenu" "fieldName" "FlmMods" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedmods.res" "OnlyActiveUser" "1"
 }
"BtnBack" { "ControlName" "L4D360HybridButton" "fieldName" "BtnBack" "xpos" "c-215" "ypos" "337" "wide" "240" "tall" "18" "labelText" "#L4D360UI_Back" "AllCaps" "1" "style" "RedButton" "command" "Back" "navUp" "BtnDefaults" "navDown" "DrpCategory"
 }

 "DrpCategory" { "ControlName" "DropDownMenu" "fieldName" "DrpCategory" "cycleSelection" "0" "xpos" "c-215" "ypos" "82" "wide" "430" "tall" "20" "visible" "1" "enabled" "1" "navUp" "BtnBack" "navDown" "DrpCSSWeapons"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_Advanced_Category" "style" "DropDownButton" "ShowDropDownIndicator" "1" "AllCaps" "0" "command" "FlmCategory" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmCategory" { "ControlName" "FlyoutMenu" "fieldName" "FlmCategory" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedcategory.res" "OnlyActiveUser" "1" }
 "LblOptionHelp" { "ControlName" "Label" "fieldName" "LblOptionHelp" "xpos" "c-215" "ypos" "276" "wide" "430" "tall" "30" "font" "Default" "wrap" "1" "textAlignment" "north-west" }
 "BtnDefaults" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDefaults" "xpos" "c-215" "ypos" "309" "wide" "215" "tall" "20" "labelText" "#L4D360UI_AdvancedDefaults" "AllCaps" "1" "style" "DefaultButton" "command" "Defaults" "navUp" "DrpCategory" "navDown" "BtnBack" }
 "DrpThirdPersonShoulder" { "ControlName" "DropDownMenu" "fieldName" "DrpThirdPersonShoulder" "xpos" "c-215" "ypos" "250" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpMagazineAmmo" "navDown" "BtnDefaults"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_ThirdPersonShoulder" "AllCaps" "0" "style" "DropDownButton" "command" "FlmThirdPersonShoulder" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmThirdPersonShoulder" { "ControlName" "FlyoutMenu" "fieldName" "FlmThirdPersonShoulder" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedthirdpersonshoulder.res" "OnlyActiveUser" "1" }
 "DrpPlayerVotes" { "ControlName" "DropDownMenu" "fieldName" "DrpPlayerVotes" "xpos" "c-215" "ypos" "151" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpProximityVoice" "navDown" "DrpSurvivorHitgroups"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_PlayerVotes" "style" "DropDownButton" "AllCaps" "1" "command" "FlmPlayerVotes" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmPlayerVotes" { "ControlName" "FlyoutMenu" "fieldName" "FlmPlayerVotes" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedplayervotes.res" "OnlyActiveUser" "1"
 }
 "DrpKickVotes" { "ControlName" "DropDownMenu" "fieldName" "DrpKickVotes" "xpos" "c-215" "ypos" "151" "wide" "430" "tall" "20" "visible" "0" "enabled" "1" "navUp" "DrpProximityVoice" "navDown" "DrpSurvivorHitgroups"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "xpos" "0" "ypos" "0" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_KickVotes" "style" "DropDownButton" "AllCaps" "1" "command" "FlmKickVotes" "ActivationType" "1" "OnlyActiveUser" "1"
 }
 }
 "FlmKickVotes" { "ControlName" "FlyoutMenu" "fieldName" "FlmKickVotes" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedkickvotes.res" "OnlyActiveUser" "1"
 }

 "BtnPrevPage" { "ControlName" "L4D360HybridButton" "fieldName" "BtnPrevPage" "xpos" "c-215" "ypos" "251" "wide" "145" "tall" "20" "visible" "0" "labelText" "#L4D360UI_Advanced_PrevPage" "style" "DefaultButton" "command" "PrevPage" }
 "LblPageNumber" { "ControlName" "Label" "fieldName" "LblPageNumber" "xpos" "c-70" "ypos" "251" "wide" "140" "tall" "20" "visible" "0" "font" "Default" "textAlignment" "center" }
 "BtnNextPage" { "ControlName" "L4D360HybridButton" "fieldName" "BtnNextPage" "xpos" "c+82" "ypos" "251" "wide" "133" "tall" "20" "visible" "0" "labelText" "#L4D360UI_Advanced_NextPage" "style" "DefaultButton" "command" "NextPage" }
 "BtnPresets" { "ControlName" "L4D360HybridButton" "fieldName" "BtnPresets" "xpos" "c+15" "ypos" "309" "wide" "200" "tall" "20" "labelText" "#L4D360UI_AdvancedPreset_Title" "AllCaps" "1" "style" "DefaultButton" "command" "Presets" }
 "LblSavedPresets" { "ControlName" "Label" "fieldName" "LblSavedPresets" "xpos" "c-215" "ypos" "106" "wide" "430" "tall" "18" "visible" "0" "font" "Default" "labelText" "#L4D360UI_AdvancedPreset_Select" }
 "CmbPresets" { "ControlName" "ComboBox" "fieldName" "CmbPresets" "xpos" "c-215" "ypos" "128" "wide" "282" "tall" "23" "visible" "0" "editable" "0" "tabPosition" "1" "navUp" "BtnBack" "navDown" "BtnApplyPreset" "navRight" "BtnApplyPreset" }
 "BtnApplyPreset" { "ControlName" "L4D360HybridButton" "fieldName" "BtnApplyPreset" "xpos" "c+84" "ypos" "128" "wide" "131" "tall" "23" "visible" "0" "tabPosition" "2" "labelText" "#L4D360UI_AdvancedPreset_Apply" "style" "DefaultButton" "command" "ApplyPreset" "navUp" "CmbPresets" "navDown" "TxtPresetName" "navLeft" "CmbPresets" }
 "LblNewPreset" { "ControlName" "Label" "fieldName" "LblNewPreset" "xpos" "c-215" "ypos" "189" "wide" "430" "tall" "18" "visible" "0" "font" "Default" "labelText" "#L4D360UI_AdvancedPreset_NewName" }
 "TxtPresetName" { "ControlName" "TextEntry" "fieldName" "TxtPresetName" "maxchars" "36" "unicode" "1" "xpos" "c-215" "ypos" "211" "wide" "282" "tall" "23" "visible" "0" "tabPosition" "3" "navUp" "BtnApplyPreset" "navDown" "BtnSavePreset" "navRight" "BtnSavePreset" }
 "BtnSavePreset" { "ControlName" "L4D360HybridButton" "fieldName" "BtnSavePreset" "xpos" "c+84" "ypos" "211" "wide" "131" "tall" "23" "visible" "0" "tabPosition" "4" "labelText" "#L4D360UI_AdvancedPreset_Save" "style" "DefaultButton" "command" "SavePreset" "navUp" "TxtPresetName" "navDown" "BtnBack" "navLeft" "TxtPresetName" }
 "LblPresetStatus" { "ControlName" "Label" "fieldName" "LblPresetStatus" "xpos" "c-215" "ypos" "260" "wide" "430" "tall" "46" "visible" "0" "font" "Default" "wrap" "1" "textAlignment" "north-west" }
 "DrpWeaponRecoil" { "ControlName" "DropDownMenu" "fieldName" "DrpWeaponRecoil" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_AdvancedFilters_WeaponRecoil" "style" "DropDownButton" "command" "FlmWeaponRecoil" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmWeaponRecoil" { "ControlName" "FlyoutMenu" "fieldName" "FlmWeaponRecoil" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedweaponrecoil.res" "OnlyActiveUser" "1" }
 "DrpCinematicCamera" { "ControlName" "DropDownMenu" "fieldName" "DrpCinematicCamera" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_CinematicCamera" "style" "DropDownButton" "command" "FlmCinematicCamera" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmCinematicCamera" { "ControlName" "FlyoutMenu" "fieldName" "FlmCinematicCamera" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedcinematiccamera.res" "OnlyActiveUser" "1" }
 "DrpEnvironment" { "ControlName" "DropDownMenu" "fieldName" "DrpEnvironment" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_Environment" "style" "DropDownButton" "command" "FlmEnvironment" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmEnvironment" { "ControlName" "FlyoutMenu" "fieldName" "FlmEnvironment" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedenvironment.res" "OnlyActiveUser" "1" }
 "DrpActiveRagdoll" { "ControlName" "DropDownMenu" "fieldName" "DrpActiveRagdoll" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_ActiveRagdoll" "style" "DropDownButton" "command" "FlmActiveRagdoll" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmActiveRagdoll" { "ControlName" "FlyoutMenu" "fieldName" "FlmActiveRagdoll" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedactiveragdoll.res" "OnlyActiveUser" "1" }
 "DrpVoteCalls" { "ControlName" "DropDownMenu" "fieldName" "DrpVoteCalls" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_VoteCalls" "style" "DropDownButton" "command" "FlmVoteCalls" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmVoteCalls" { "ControlName" "FlyoutMenu" "fieldName" "FlmVoteCalls" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedvotecalls.res" "OnlyActiveUser" "1" }
 "DrpGlobalVotes" { "ControlName" "DropDownMenu" "fieldName" "DrpGlobalVotes" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_GlobalVotes" "style" "DropDownButton" "command" "FlmGlobalVotes" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmGlobalVotes" { "ControlName" "FlyoutMenu" "fieldName" "FlmGlobalVotes" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedglobalvotes.res" "OnlyActiveUser" "1" }
 "DrpSpectatorVotes" { "ControlName" "DropDownMenu" "fieldName" "DrpSpectatorVotes" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_SpectatorVotes" "style" "DropDownButton" "command" "FlmSpectatorVotes" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmSpectatorVotes" { "ControlName" "FlyoutMenu" "fieldName" "FlmSpectatorVotes" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedspectatorvotes.res" "OnlyActiveUser" "1" }
 "DrpImprovedVotes" { "ControlName" "DropDownMenu" "fieldName" "DrpImprovedVotes" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_ImprovedVotes" "style" "DropDownButton" "command" "FlmImprovedVotes" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmImprovedVotes" { "ControlName" "FlyoutMenu" "fieldName" "FlmImprovedVotes" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedimprovedvotes.res" "OnlyActiveUser" "1" }
 "DrpAllMeleeWeapons" { "ControlName" "DropDownMenu" "fieldName" "DrpAllMeleeWeapons" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_AllMeleeWeapons" "style" "DropDownButton" "command" "FlmAllMeleeWeapons" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmAllMeleeWeapons" { "ControlName" "FlyoutMenu" "fieldName" "FlmAllMeleeWeapons" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedallmeleeweapons.res" "OnlyActiveUser" "1" }
 "DrpAntiCheatz" { "ControlName" "DropDownMenu" "fieldName" "DrpAntiCheatz" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_LobbyAdvanced_AntiCheatz" "style" "DropDownButton" "command" "FlmAntiCheatz" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmAntiCheatz" { "ControlName" "FlyoutMenu" "fieldName" "FlmAntiCheatz" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedanticheatz.res" "OnlyActiveUser" "1" }
 "DrpVanilla" { "ControlName" "DropDownMenu" "fieldName" "DrpVanilla" "xpos" "c-215" "ypos" "105" "wide" "430" "tall" "20" "visible" "0" "enabled" "1"
 "BtnDropButton" { "ControlName" "L4D360HybridButton" "fieldName" "BtnDropButton" "wide" "430" "tall" "20" "labelText" "#L4D360UI_AdvancedFilters_Rules" "style" "DropDownButton" "command" "FlmVanilla" "ActivationType" "1" "OnlyActiveUser" "1" } }
 "FlmVanilla" { "ControlName" "FlyoutMenu" "fieldName" "FlmVanilla" "visible" "0" "wide" "0" "tall" "0" "zpos" "4" "InitialFocus" "Btn0" "ResourceFile" "resource/UI/L4D360UI/dropdownadvancedvanilla.res" "OnlyActiveUser" "1" }
}
