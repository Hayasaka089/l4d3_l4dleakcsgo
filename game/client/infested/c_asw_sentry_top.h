#ifndef _INCLUDED_C_ASW_SENTRY_TOP_H
#define _INCLUDED_C_ASW_SENTRY_TOP_H

class C_ASW_Sentry_Top : public C_BaseAnimating
{
public:
	DECLARE_CLASS( C_ASW_Sentry_Top, C_BaseAnimating );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Sentry_Top();
	virtual void ProcessMuzzleFlashEvent();
	float GetMuzzleFlashScale();
	int GetMuzzleAttachment();


private:
	C_ASW_Sentry_Top( const C_ASW_Sentry_Top & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_SENTRY_TOP_H */