#ifndef _INCLUDED_ASW_MAP_BUILDER_H
#define _INCLUDED_ASW_MAP_BUILDER_H
#ifdef _WIN32
#pragma once
#endif

enum MapBuildStage
{
	STAGE_NONE = 0,
	STAGE_GENERATE,
	STAGE_VBSP,
	STAGE_VVIS,
	STAGE_VRAD
};

#define MAP_BUILD_OUTPUT_BUFFER_SIZE 4096
#define MAP_BUILD_OUTPUT_BUFFER_HALF_SIZE 2048


// this class manages generation and compilation of maps
class CASW_Map_Builder
{
public:
	CASW_Map_Builder();
	virtual ~CASW_Map_Builder();

	virtual void Update();

	void ScheduleMapGeneration(const char* pszMap, int iRandomSeed, const float fTime);
	void ScheduleMapBuild(const char* pszMap, const float fTime);

	float GetProgress() { return m_fProgress; }
	const char* GetStatusMessage() { return m_szStatusMessage; }
	const char* GetMapName() { return m_szMapName; }
	MapBuildStage GetMapBuildStage() { return m_iBuildStage; }
	
private:
	void BuildMap(const char* pszMap);

	void Execute(const char* pszCmd, ...);
	void Execute(const char* pszCmd, const char* pszCmdLine);

	void ProcessExecution();
	void FinishExecution();
	void UpdateProgress();
	char m_szProcessBuffer[MAP_BUILD_OUTPUT_BUFFER_SIZE];
	int m_iOutputBufferPos;
	char m_szOutputBuffer[MAP_BUILD_OUTPUT_BUFFER_SIZE];
	bool m_bRunningProcess, m_bFinishedExecution;
	int m_iProcessReturnValue;
	HANDLE m_hChildStdinRd, m_hChildStdinWr, m_hChildStdoutRd, m_hChildStdoutWr, m_hChildStderrWr; 
	HANDLE m_hProcess;

	float m_fStartBuildTime;
	int m_iCurrentBuildSearch;
	MapBuildStage m_iBuildStage;
	char m_szMapName[64];
	bool m_bRunMapAfterBuild;

	// progress
	float m_fProgress;
	char m_szStatusMessage[128];

	// random generation
	bool m_bStartedGeneration;
	float m_fStartGenerationTime;
	int m_iRandomSeed;
};

#endif // _INCLUDED_ASW_MAP_BUILDER_H