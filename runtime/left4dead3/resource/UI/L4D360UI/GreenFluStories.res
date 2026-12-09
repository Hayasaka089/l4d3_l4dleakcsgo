"Resource/UI/L4D360UI/GreenFluStories.res"
{
 "GreenFluStories" { "ControlName" "Frame" "fieldName" "GreenFluStories" "xpos" "0" "ypos" "0" "wide" "f0" "tall" "480" "visible" "1" }
 "Stories" { "ControlName" "ListPanel" "fieldName" "Stories" "xpos" "c-285" "ypos" "108" "wide" "240" "tall" "225" "visible" "1" "enabled" "1" "tabPosition" "1" }
 "StoryImage" { "ControlName" "ImagePanel" "fieldName" "StoryImage" "xpos" "c-25" "ypos" "108" "wide" "305" "tall" "105" "image" "maps/unknown" "scaleImage" "1" }
 "StoryTitle" { "ControlName" "Label" "fieldName" "StoryTitle" "xpos" "c-25" "ypos" "218" "wide" "305" "tall" "24" "font" "DefaultLarge" }
 "Portrait" { "ControlName" "ImagePanel" "fieldName" "Portrait" "xpos" "c-25" "ypos" "250" "wide" "32" "tall" "32" "scaleImage" "1" }
 "Character" { "ControlName" "Label" "fieldName" "Character" "xpos" "c+15" "ypos" "246" "wide" "265" "tall" "22" "font" "Default" }
 "Location" { "ControlName" "Label" "fieldName" "Location" "xpos" "c+15" "ypos" "268" "wide" "265" "tall" "20" "font" "Default" }
 "Description" { "ControlName" "Label" "fieldName" "Description" "xpos" "c-25" "ypos" "293" "wide" "305" "tall" "98" "font" "Default" "wrap" "1" }
 "DifficultyLabel" { "ControlName" "Label" "fieldName" "DifficultyLabel" "xpos" "c-285" "ypos" "350" "wide" "90" "tall" "20" "labelText" "#L4D360UI_GFS_Menu_Difficulty" }
 "Difficulty" { "ControlName" "ComboBox" "fieldName" "Difficulty" "xpos" "c-190" "ypos" "349" "wide" "145" "tall" "24" "visible" "1" "tabPosition" "2" }
 "Status" { "ControlName" "Label" "fieldName" "Status" "xpos" "c-285" "ypos" "395" "wide" "565" "tall" "25" "font" "Default" "wrap" "1" }
 "BtnStart" { "ControlName" "L4D360HybridButton" "fieldName" "BtnStart" "xpos" "c+85" "ypos" "429" "wide" "195" "tall" "20" "labelText" "#L4D360UI_GFS_Menu_Start" "style" "RedButton" "command" "StartStory" "navUp" "Difficulty" "navDown" "BtnBack" "tabPosition" "3" }
 "BtnBack" { "ControlName" "L4D360HybridButton" "fieldName" "BtnBack" "xpos" "c-285" "ypos" "429" "wide" "195" "tall" "20" "labelText" "#L4D360UI_Back" "style" "DefaultButton" "command" "Back" "navUp" "Difficulty" "navDown" "Stories" "tabPosition" "4" }
}
