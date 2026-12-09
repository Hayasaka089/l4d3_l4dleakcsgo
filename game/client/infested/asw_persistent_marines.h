#ifndef _INCLUDED_ASW_PERSISTENT_MARINES_H
#define _INCLUDED_ASW_PERSISTENT_MARINES_H

class CASW_Marine_Profile;

class CASW_Persistent_Marines
{
public:
	CASW_Persistent_Marines();
	virtual ~CASW_Persistent_Marines();

	// recruiting
	void GenerateRecruits();
	int GetNumRecruits();
	CASW_Marine_Profile* GetRecruit( int iRecruitNum );
	bool HireRecruit( int iRecruitNum );
	bool HireRecruit( CASW_Marine_Profile* pProfile );

	// player's stored marines
	int GetNumPersistentMarines();
	CASW_Marine_Profile* GetPersistentMarine( int iMarineNum );
	CASW_Marine_Profile* GetPersistentMarineByID( int iPersistentMarineID );
	
	void UpdatePersistentMarine( int iPersistentMarineID, CASW_Marine_Profile *pNewProfile );

	// skill points
	void AwardSkillPoints( int m_iPersistentMarineID, int iNumSkillPoints );
	bool SpendSkill( CASW_Marine_Profile *pProfile, int iSkillIndex );
	bool CanSpendPoint( CASW_Marine_Profile *pProfile, int iSkillIndex );

	// temp:  Eventually, the server would get the persistent marine from Steam instead of relying on the insecure client
	void UploadAndSelectPersistentMarine( CASW_Marine_Profile *pProfile );

private:
	void LoadPersistentMarines();
	void SavePersistentMarines();

	CUtlVector<CASW_Marine_Profile*> m_Recruits;
	CUtlVector<CASW_Marine_Profile*> m_PersistentMarines;

	bool m_bLoadedPersistentMarines;

	int m_iHighestPersistentID;
};

CASW_Persistent_Marines* ASWPersistentMarines();

#endif // _INCLUDED_ASW_PERSISTENT_MARINES_H