/* Play two seconds on the only wave output of the XP guest, then close it. */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>

#define RATE 48000
static short samples[RATE * 2 * 2];

int main(void)
{
    WAVEFORMATEX format;
    WAVEOUTCAPSA caps;
    HWAVEOUT output;
    WAVEHDR buffer;
    HANDLE event;
    unsigned i;
    MMRESULT result, reset, unprepare, close;
    DWORD wait = WAIT_FAILED;

    if (waveOutGetNumDevs() != 1 || waveOutGetDevCapsA(0, &caps, sizeof(caps))) {
        puts("Expected one wave output");
        return 1;
    }
    printf("Wave output: %s\n", caps.szPname);
    ZeroMemory(&format, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = RATE;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = RATE * format.nBlockAlign;
    for (i = 0; i < sizeof(samples) / sizeof(samples[0]); i++)
        samples[i] = (i / 100) % 2 ? 4096 : -4096;

    event = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!event)
        return 2;
    result = waveOutOpen(&output, 0, &format, (DWORD)event, 0, CALLBACK_EVENT);
    if (result) {
        printf("waveOutOpen: %u\n", result);
        CloseHandle(event);
        return 3;
    }
    ZeroMemory(&buffer, sizeof(buffer));
    buffer.lpData = (LPSTR)samples;
    buffer.dwBufferLength = sizeof(samples);
    result = waveOutPrepareHeader(output, &buffer, sizeof(buffer));
    if (result) {
        printf("waveOutPrepareHeader: %u\n", result);
        waveOutClose(output);
        CloseHandle(event);
        return 4;
    }
    ResetEvent(event);
    result = waveOutWrite(output, &buffer, sizeof(buffer));
    if (!result)
        wait = WaitForSingleObject(event, 10000);
    i = buffer.dwFlags & WHDR_DONE;
    reset = waveOutReset(output);
    unprepare = waveOutUnprepareHeader(output, &buffer, sizeof(buffer));
    close = waveOutClose(output);
    CloseHandle(event);
    printf("write=%u wait=%lu done=%u reset=%u unprepare=%u close=%u\n",
           result, wait, i != 0, reset, unprepare, close);
    return result || wait != WAIT_OBJECT_0 || !i || reset || unprepare || close;
}
