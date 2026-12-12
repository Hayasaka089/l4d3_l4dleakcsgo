#ifndef CLIENT_TERROR_DESTRUCTIBLE_H
#define CLIENT_TERROR_DESTRUCTIBLE_H
#include "c_baseentity.h"
#include "terror/DestructionGeometry.h"
#include "tier0/threadtools.h"
#define DESTRUCTION_MAX_CUTS 32
class C_Destructible : public C_BaseEntity
{
  public:
	DECLARE_CLASS( C_Destructible, C_BaseEntity );
	DECLARE_CLIENTCLASS();
	C_Destructible();
	~C_Destructible();
	void OnDataChanged( DataUpdateType_t );
	void ClientThink() OVERRIDE;
	void EmitFractureDust( const Vector &localPosition, float radius, bool warning );
	int DrawModel( int flags, const RenderableInstance_t &instance ) OVERRIDE;
	bool UsesFractureMesh() const
	{
		return !m_cellID && ( m_cutCount > 0 || m_fragmentParent.IsValid() || m_charAmount > 0 );
	}
	IClientModelRenderable *GetClientModelRenderable() OVERRIDE
	{
		// Brush batching bypasses DrawModel and would draw the intact brush for
		// both damaged walls and each debris child. Runtime geometry must opt out.
		return UsesFractureMesh() || m_crackStage > 0 ? NULL : BaseClass::GetClientModelRenderable();
	}
	void GetRenderBounds( Vector &mins, Vector &maxs ) OVERRIDE;
	bool TestCollision( const Ray_t &, unsigned int, trace_t & );
	std::vector<DestructionGeometry::Solid> Geometry(
	    int count = -1, std::vector<DestructionGeometry::Solid> *removed = NULL );
	void EnsureGeometry( bool collision = false );
	void RemovedGeometry( int cut, std::vector<DestructionGeometry::Solid> &out );
	void ReleaseRenderMeshes();
	void DrawCracks( int flags );
	struct RenderVertex
	{
		Vector position, normal;
		Vector bakedLight; // Negative X means this vertex needs ambient lighting.
		float u, v;
		bool authoredUV;
		bool interior;
	};
	struct RenderBatch
	{
		IMaterial *material;
		float bakedPeak = 0;
		std::vector<RenderVertex> vertices;
	};
	std::vector<RenderBatch> m_renderBatches;
	bool m_boundaryReady = false;
	Vector m_geometryMins, m_geometryMaxs;
	Vector m_renderMins, m_renderMaxs;
	Vector m_lightCube[6];
	Vector m_dynamicCube[6];
	Vector m_ambientFill;
	Vector m_lightOrigin;
	Vector m_crackPosition, m_crackNormal;
	Vector m_cachedCrackPosition, m_cachedCrackNormal;
	std::vector<Vector> m_crackTriangles;
	int m_crackStage = 0, m_cachedCrackStage = -1, m_cachedCrackVersion = -1;
	float m_crackRadius = 0, m_cachedCrackRadius = 0;
	float m_nextLightSample = 0;
	bool m_renderReady = false;
	int m_renderProfile = -1;
	int m_renderVersion = -1;
	ShadowType_t ShadowCastType()
	{
		return IsEffectActive( EF_NODRAW | EF_NOSHADOW ) || UsesFractureMesh()
		           ? SHADOWS_NONE : SHADOWS_RENDER_TO_TEXTURE;
	}
	int m_replayCount = -1;
	int m_replayModel = -1;
	std::vector<DestructionGeometry::Solid> m_replayGeometry, m_replayRemoved;
	int m_state, m_version, m_cellID;
	int m_cutCount, m_fragmentCut, m_fragmentOrdinal, m_fragmentSpan, m_profile;
	Vector m_cutPosition[DESTRUCTION_MAX_CUTS];
	float m_cutRadius[DESTRUCTION_MAX_CUTS];
	int m_cutSeed[DESTRUCTION_MAX_CUTS];
	CHandle<C_Destructible> m_fragmentParent;
	bool m_burning;
	float m_charAmount = 0;
	Vector m_burnPosition;
	int m_woodGrain = -1;
	int m_fragmentCount = 0;
	bool m_unstable;
	Vector m_warningPosition;
	int m_effectCutCount = 0;
	CPhysCollide *m_collision;
	CThreadFastMutex m_collisionMutex;
	bool m_collisionAttempted = false;
	int m_cachedVersion, m_cachedParentVersion;
	std::vector<DestructionGeometry::Solid> m_geometry;
	std::vector<DestructionGeometry::Solid> m_drawGeometry;
	DestructionGeometry::RemovalHistory m_removedHistory;
	float m_fragmentSize;
	int m_interiorIndex, m_exteriorIndex;
	int m_renderInterior = -2, m_renderExterior = -2;
};
#endif
