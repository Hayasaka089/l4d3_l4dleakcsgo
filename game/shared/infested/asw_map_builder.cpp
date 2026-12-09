#include "cbase.h"
#include "convar.h"
#include "asw_map_builder.h"
#include "missionchooser/iasw_mission_chooser_source.h"
#include "missionchooser/iasw_random_missions.h"

// includes needed for the creating of a new process and handling its output
// ASW TODO: Handle Linux/Xbox way of doing this
#pragma warning( disable : 4005 )
#include <windows.h>
#include <iostream>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CASW_Map_Builder::CASW_Map_Builder()
{
	m_szMapName[0] = '\0';
	m_iBuildStage = STAGE_NONE;
	m_iCurrentBuildSearch = 0;
	m_bRunningProcess = false;
	m_bFinishedExecution = false;	
	m_bStartedGeneration = false;
	m_fStartGenerationTime = 0;
	m_fStartBuildTime = 0;
	m_fProgress = 0;
	m_iRandomSeed = 0;
	Q_snprintf( m_szStatusMessage, sizeof( m_szStatusMessage ), "Generating map..." );
}

CASW_Map_Builder::~CASW_Map_Builder()
{

}

void CASW_Map_Builder::Update()
{
	if (m_bRunningProcess)
	{
		ProcessExecution();
	}
	else if ( m_iBuildStage == STAGE_GENERATE )
	{
		if ( Plat_FloatTime() > m_fStartGenerationTime )
		{
			IASW_Random_Missions *pRandomMissions = missionchooser ? missionchooser->RandomMissions() : NULL;
			if ( pRandomMissions )
			{
				if ( !m_bStartedGeneration )
				{
					CGenerated_Mission_Criteria criteria;
					criteria.m_iSize = 140;
					criteria.m_iRandomSeed = m_iRandomSeed;
					criteria.m_bLinear = ( RandomFloat() < 0.5f );
					Q_snprintf( criteria.m_szThemeName, sizeof( criteria.m_szThemeName ), "Rydberg" );
					pRandomMissions->GenerateMission( &criteria );
					m_bStartedGeneration = true;
				}
				else
				{
					if ( pRandomMissions->IsGenerating() )
					{
						pRandomMissions->UpdateGenerator();
					}
					else
					{
						// finished
						Msg("Map layout generated\n");
						m_iBuildStage = STAGE_NONE;

						if ( pRandomMissions->SaveGeneratedMap( m_szMapName ) )
						{
							// now build the map
							BuildMap(m_szMapName);
							m_fStartBuildTime = 0;
						}
						else
						{
							Msg("Failed to save generated map\n");
						}
					}
				}
			}
			else
			{
				Msg( "Failed to get RandomMissions\n" );
			}
		}
	}
	else if (m_fStartBuildTime > 0 && m_fStartBuildTime <= Plat_FloatTime())
	{
		BuildMap(m_szMapName);
		m_fStartBuildTime = 0;
	}
}

void CASW_Map_Builder::Execute(const char* pszCmd, ...)
{
	va_list marker;
	static char buffer[8192];

	va_start(marker, pszCmd);
	Q_vsnprintf(buffer, sizeof(buffer), pszCmd, marker);
	va_end(marker);	

	return Execute(pszCmd, buffer);
}

void CASW_Map_Builder::Execute(const char* pszCmd, const char* pszCmdLine)
{
	m_bFinishedExecution = false;
	m_iProcessReturnValue = -1;
	SECURITY_ATTRIBUTES saAttr; 

	// Set the bInheritHandle flag so pipe handles are inherited.
	saAttr.nLength = sizeof(SECURITY_ATTRIBUTES); 
	saAttr.bInheritHandle = TRUE; 
	saAttr.lpSecurityDescriptor = NULL; 

	// Create a pipe for the child's STDOUT. 
	if(CreatePipe(&m_hChildStdoutRd, &m_hChildStdoutWr, &saAttr, 0))
	{
		if(CreatePipe(&m_hChildStdinRd, &m_hChildStdinWr, &saAttr, 0))
		{
			if (DuplicateHandle(GetCurrentProcess(),m_hChildStdoutWr, GetCurrentProcess(),&m_hChildStderrWr,0, TRUE,DUPLICATE_SAME_ACCESS))
			{
				/* Now create the child process. */ 
				STARTUPINFO si;
				memset(&si, 0, sizeof si);
				si.cb = sizeof(si);
				si.dwFlags = STARTF_USESTDHANDLES;
				si.hStdInput = m_hChildStdinRd;
				si.hStdError = m_hChildStderrWr;
				si.hStdOutput = m_hChildStdoutWr;
				PROCESS_INFORMATION pi;
				char cmdbuffer[512];
				Q_snprintf(cmdbuffer, sizeof(cmdbuffer), "%s %s", pszCmd, pszCmdLine);
				Msg("Sending command %s\n", cmdbuffer);
				// run the process from the current game's map directory				
				char dirbuffer[512];
#ifdef CLIENT_DLL
				Q_snprintf(dirbuffer, sizeof(dirbuffer), "%s/maps", engine->GetGameDirectory());
#else
				Q_snprintf(dirbuffer, sizeof(dirbuffer), "%s/maps", "infested" );
#endif
				Msg("  from directory %s\n", dirbuffer);

				if(CreateProcess(pszCmd, cmdbuffer, NULL, NULL, TRUE, 
					DETACHED_PROCESS | BELOW_NORMAL_PRIORITY_CLASS, NULL, dirbuffer, &si, &pi))
				{
					m_hProcess = pi.hProcess;
					m_bRunningProcess = true;
					m_bFinishedExecution = false;

					// do one process of the execution
					ProcessExecution();					
				}
				else
				{
					Msg("* Could not execute the command:\r\n   %s\r\n", cmdbuffer);
					m_bRunningProcess = false;
					FinishExecution();	// closes all handles
				}								
			}
			else
			{
				// close the 4 handles we've opened so far
				CloseHandle(m_hChildStdinRd);
				CloseHandle(m_hChildStdinWr);
				CloseHandle(m_hChildStdoutRd);
				CloseHandle(m_hChildStdoutWr);
			}
		}
		else
		{
			// close the 2 handles we've opened so far
			CloseHandle(m_hChildStdoutRd);
			CloseHandle(m_hChildStdoutWr);
		}
	}
}

void CASW_Map_Builder::ProcessExecution()
{
	DWORD dwCount = 0;
	DWORD dwRead = 0;

	// read from input handle
	PeekNamedPipe(m_hChildStdoutRd, NULL, NULL, NULL, &dwCount, NULL);
	if (dwCount)
	{
		dwCount = min (dwCount, 4096 - 1);
		ReadFile(m_hChildStdoutRd, m_szProcessBuffer, dwCount, &dwRead, NULL);
	}
	if(dwRead)
	{
		m_szProcessBuffer[dwRead] = 0;
		UpdateProgress();
		Msg(m_szProcessBuffer);
	}
	// check process termination
	else if(VCRHook_WaitForSingleObject(m_hProcess, 1000) != WAIT_TIMEOUT)
	{
		if(m_bFinishedExecution)
		{
			m_iProcessReturnValue = 0;
			FinishExecution();
		}
		else
		{
			m_bFinishedExecution = true;
		}
	}	
}

// called when one of our processes finishes
void CASW_Map_Builder::FinishExecution()
{
	m_bRunningProcess = false;	// next time we get it

	CloseHandle(m_hChildStderrWr);

	CloseHandle(m_hChildStdinRd);
	CloseHandle(m_hChildStdinWr);

	CloseHandle(m_hChildStdoutRd);
	CloseHandle(m_hChildStdoutWr);

	if (m_iBuildStage == STAGE_VBSP && m_iProcessReturnValue == 0)
	{
		char buffer[512];
		Q_snprintf(buffer, sizeof(buffer), "-low -game ..\\ -radius_override 2500 %s", m_szMapName);	// todo: add code to chop into 256 blocks here
		Execute("bin/vvis.exe", buffer);
		m_iBuildStage = STAGE_VVIS;
	}
	else if (m_iBuildStage == STAGE_VVIS && m_iProcessReturnValue == 0)
	{
		char buffer[512];
		Q_snprintf(buffer, sizeof(buffer), "-low -game ..\\ -StaticPropLighting -nossprops -bounce 0 %s", m_szMapName);
		Execute("bin/vrad.exe", buffer);
		m_iBuildStage = STAGE_VRAD;
	}
	else if (m_iBuildStage == STAGE_VRAD && m_iProcessReturnValue == 0)
	{
		m_iBuildStage = STAGE_NONE;
		Msg("Map Build finished!\n");
		m_fProgress = 1.0f;
		Q_snprintf( m_szStatusMessage, sizeof( m_szStatusMessage ), "Build complete!" );
	}
	if (m_iProcessReturnValue == -1)
	{
		//Msg("Map Build error\n");
	}
}

// search terms used to work out how far through the build we are
static char const *s_szProgressTerms[]={
	"Valve Software - vbsp.exe",
	"ProcessBlock_Thread:",
	"Processing areas",
	"WriteBSP...",	
	"Displacement Alpha",
	"Building Physics collision data",
	"Valve Software - vvis.exe",
	"BasePortalVis:",
	"PortalFlow:",
	"Valve Software - vrad.exe",
	"BuildFacelights:",
	"FinalLightFace:",
	"ThreadComputeLeafAmbient:",
	"Computing static prop lighting"
};

static char const *s_szStatusLabels[]={
	"Creating BSP...",
	"Creating BSP...",
	"Creating BSP...",
	"Creating BSP...",
	"Creating BSP...",
	"Creating BSP...",
	"Calculating visibility...",
	"Calculating visibility...",
	"Calculating visibility...",
	"Calculating lighting...",
	"Calculating lighting...",
	"Calculating lighting...",
	"Calculating lighting...",
	"Calculating prop lighting...",
};

// monitor output from our process to determine which part of the build we're in
void CASW_Map_Builder::UpdateProgress()
{
	// copy the new chars into our buffer
	int newcharslen = Q_strlen(m_szProcessBuffer);
	for (int i=0;i<newcharslen;i++)
	{
		m_szOutputBuffer[m_iOutputBufferPos++] = m_szProcessBuffer[i];
		// if we go over the end of our output buffer, then shift everything back by half the buffer and continue
		if (m_iOutputBufferPos >= MAP_BUILD_OUTPUT_BUFFER_SIZE)
		{
			for (int k=0;k<MAP_BUILD_OUTPUT_BUFFER_HALF_SIZE;k++)
			{
				m_szOutputBuffer[k] = m_szOutputBuffer[k + MAP_BUILD_OUTPUT_BUFFER_HALF_SIZE];
			}
			m_iOutputBufferPos = MAP_BUILD_OUTPUT_BUFFER_HALF_SIZE;
		}
	}

	// now scan our buffer for progress messages in reverse order
	int iNumSearch = NELEMS(s_szProgressTerms);
	for (int iSearch=iNumSearch-1;iSearch>m_iCurrentBuildSearch;iSearch--)
	{
		char *pos = Q_strstr(m_szOutputBuffer, s_szProgressTerms[iSearch]);
		if ( pos )
		{
			//Msg("Output (%s) matched (%s) result %s at %d\n", m_szOutputBuffer, s_szProgressTerms[iSearch], pos, pos - m_szOutputBuffer);
			m_iCurrentBuildSearch = iSearch;
			m_fProgress = float(iSearch) / float (iNumSearch);
			if (Q_strlen(s_szStatusLabels[iSearch]) > 0)
			{
				Q_snprintf( m_szStatusMessage, sizeof(m_szStatusMessage), "%s", s_szStatusLabels[iSearch] );

			}
			break;
		}
	}
}

// schedules a map to be compiled
void CASW_Map_Builder::ScheduleMapBuild(const char* pszMap, const float fTime)
{
	Q_snprintf(m_szMapName, sizeof(m_szMapName), "%s", pszMap);
	m_fStartBuildTime = fTime;
}

// schedules a map to be randomly generated
void CASW_Map_Builder::ScheduleMapGeneration(const char* pszMap, int iRandomSeed, const float fTime)
{
	Q_snprintf(m_szMapName, sizeof(m_szMapName), "%s", pszMap);
	m_fStartGenerationTime = fTime;
	m_fStartBuildTime = 0;
	m_bStartedGeneration = false;
	m_iBuildStage = STAGE_GENERATE;
	m_iRandomSeed = iRandomSeed;

	Msg("CASW_Map_Builder::ScheduleMapGeneration with random seed %d\n", m_iRandomSeed);
}

// starts the compilation of a map
void CASW_Map_Builder::BuildMap(const char* pszMap)
{
	if (m_iBuildStage != STAGE_NONE)
	{
		Msg("Unable to build map, map build already in progress!\n");
		return;
	}

	Q_snprintf(m_szMapName, sizeof(m_szMapName), "%s", pszMap);	
	char buffer[512];
	Q_snprintf(buffer, sizeof(buffer), "-low -game ..\\ %s", m_szMapName);
	Execute("bin/vbsp.exe", buffer);
	m_iBuildStage = STAGE_VBSP;
	m_iCurrentBuildSearch = 0;
	m_iOutputBufferPos = 0;
	Q_memset( &m_szOutputBuffer, 0, sizeof( m_szOutputBuffer ) );
}