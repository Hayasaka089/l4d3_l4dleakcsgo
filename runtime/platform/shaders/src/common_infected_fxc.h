//======= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ======

#ifdef PIXELSHADER
#define VS_OUTPUT PS_INPUT
#endif

struct VS_OUTPUT
{
#ifndef PIXELSHADER
	float4 projPos						: POSITION;	
#else
	#if ( !defined( _X360 ) && defined( SHADER_MODEL_PS_3_0 ) )
		float2 vPos						: VPOS;		// Normalized Screenpos, call ComputeScreenPos() to get useful 2D coordinates
	#endif
#endif

#if ( DEPTHONLY )
	float4 vWoundUvs					: TEXCOORD0;
	float4 vProjPos_flCullDist			: TEXCOORD1;			// w is cull distance for the 2nd cull sphere
#else
	#if ( HARDWAREFOGBLEND )
		#ifndef PIXELSHADER
			float fog					: FOG;
		#endif
	#endif

    #if ( !HARDWAREFOGBLEND )
		float4 vTexKillPos_fog			: TEXCOORD4;
	#elif ( WOUNDED )
		float3 vTexKillPos_fog		: TEXCOORD4;
	#endif

	float4 baseTexCoord_detailTexCoord	: TEXCOORD0;			// includes detail tex coord
	float4 lightAtten					: TEXCOORD1;
	float4 vWoundUvs					: TEXCOORD2;
	float4 worldSpaceNormal_AODepth		: TEXCOORD3;
	float3 diffuseLighting				: TEXCOORD5;			// diffuse lighting
	float3 worldPos						: TEXCOORD6;
	float4 vProjPos_flCullDist			: TEXCOORD7;			// w is cull distance for the 2nd cull sphere
#endif
};

