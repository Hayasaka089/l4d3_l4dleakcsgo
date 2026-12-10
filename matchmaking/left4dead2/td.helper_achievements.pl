foreach $idx ( 0 .. 63 )
{
	$leadzero = "0" if $idx < 10;
	$leadzero = "" if $idx >= 10;
	print( "TD_ENTRY( \"TD2.Achievements.Count.$leadzero$idx\",	DB_TD2,	DT_U16,		offsetof( TitleData2, achievements.uAchievementCount[$idx] ) ),\n" );
}

foreach $idx ( 0 .. 63 )
{
	$leadzero = "0" if $idx < 10;
	$leadzero = "" if $idx >= 10;
	print( "TD_ENTRY( \"TD2.Achievements.Comp.$leadzero$idx\",	DB_TD2,	DT_U16,		offsetof( TitleData2, achievements.uAchievementComponentBits[$idx] ) ),\n" );
}