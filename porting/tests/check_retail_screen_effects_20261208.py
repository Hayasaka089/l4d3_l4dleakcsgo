from pathlib import Path
import json
r=Path(__file__).resolve().parents[2]
def require(file,*parts):
 s=(r/file).read_text(encoding='latin1')
 for part in parts: assert part in s,(file,part)
 return s
require('materialsystem/stdshaders/Engine_Post_dx9.cpp','effectTexture = BASETEXTURE','SHADER_SAMPLER8, TEXTURE_BINDFLAGS_NONE, effectTexture','const int nLookupCount = 3','ccInfo.m_flDefaultWeight += ccInfo.m_pLookupWeights[i]','float defaultWeight[4]','nViewportWidth = MAX(1, nViewportWidth)')
require('game/client/viewpostprocess.cpp','m_pMaterialParam_VomitEnable = NULL','m_pMaterialParam_FadeColor = NULL','m_pMaterialParam_FadeType = NULL','if ( w <= 0 || h <= 0 ) return;','partialViewportPostDestRect.x - fullViewportPostDestRect.x','RenderVomitScreenSpaceParticles( pRenderContext, x, y, w, h )')
require('game/client/terror/clientterrorplayer.cpp','const bool screenView = IsAlive()','ClientLeafSystem()->RemoveRenderable(m_ITVomitScreenEffect->RenderHandle())','m_ITVomitScreenEffect->SetControlPoint( 0, vec3_origin )','m_previousVomitStart = 0.0f;')
require('engine/matsys_interface.cpp','if ( n <= 1 )','fmt = IMAGE_FORMAT_BGRA8888;')
print('PASS: screen-effect sampler fallback, LUT weights, viewport, particle lifecycle and RT alpha (static source checks)')
