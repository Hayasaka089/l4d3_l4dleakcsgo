#ifndef TERROR_DEMO_RECORDER_H
#define TERROR_DEMO_RECORDER_H
#pragma once
bool IsDemoAutoRecordEnabled();
void SetDemoAutoRecordEnabled( bool enabled );
// Also fills missing covers for existing demos when played from the library.
void RequestDemoPlaybackPreview( const char *basename );
#endif
