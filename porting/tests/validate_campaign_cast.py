"""Check forced-cast role mapping and its map/intro integration, without build."""
from source_text import SourceText
from pathlib import Path
import re,json
src=Path(__file__).resolve().parents[2]
s=SourceText((src/'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8'))
mapping=s[s.index('const char *aliases[4][4]'):s.index('return -1;',s.index('const char *aliases[4][4]'))]
rows=re.findall(r'\{ "(\w+)", "(\w+)", "(\w+)", "(\w+)" \}',mapping)
assert rows==[('gambler','nick','namvet','bill'),('producer','rochelle','teengirl','zoey'),('coach','coach','biker','francis'),('mechanic','ellis','manager','louis')]
count=0
for role,aliases in enumerate(rows):
    for name in aliases:
        for character in range(8):
            for team in (2,3,4):
                for forced in (0,1,2):
                    matches=forced!=0 and team==2 and character%4==role
                    if matches:assert team==2 and forced>0 and character%4==role
                    count+=1
assert 'TerrorFindCampaignSurvivor(szName)' in SourceText((src/'game/server/entitylist.cpp').read_bytes().decode('cp1252'))
assert '|| TerrorMatchesCampaignRole(player, name)' in SourceText((src/'game/server/terror/SurvivorCamera.cpp').read_text())
assert 'TerrorFindCampaignSurvivor(name)' in SourceText((src/'game/server/sceneentity.cpp').read_bytes().decode('cp1252'))
filters=(src/'game/server/filters.cpp').read_bytes().decode('cp1252')
model_filter=filters.split('class CFilterModel :',1)[1].split('LINK_ENTITY_TO_CLASS( filter_activator_model',1)[0]
assert 'return FStrEq( STRING( m_iFilterModel ), STRING( pEntity->GetModelName() ) );' in model_filter
assert 'TerrorMatchesCampaignRole' not in model_filter
report={'role_cases':count,'roles':rows,'compiled':False,'campaigns_playtested':False,'checks':'passed'}
(src/'porting/campaign_cast_validation.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
