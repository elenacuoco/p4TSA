/* Writes test_gap.gwf, the fixture test_18_infrastructure.py reads: one
 * channel named RAMP at 16 Hz in two 4 s frames, at GPS and at GPS + 8, so
 * 4 s are missing in between. The sample at time t is 16 * (t - GPS), so a
 * test can assert every sample from its time.
 *
 *   cc make_fixture_infrastructure.c -o make_fixture_infrastructure -lframel -lm
 *   ./make_fixture_infrastructure
 */
#include <stdio.h>
#include "FrameL.h"

#define FS 16.0     /* Hz -- small enough to keep the fixture a few kB */
#define NDATA 64    /* 4 s in one frame */
#define GPS 700000000

/* One frame of the ramp starting offset seconds after GPS. */
static int write_frame(FrFile *oFile, int offset, int number)
{
    FrameH *frame;
    FrAdcData *adc;
    int i, first = (int) (offset * FS);

    frame = FrameHNew("p4TSA-test");
    frame->frame = number;
    frame->GTimeS = GPS + offset;
    frame->GTimeN = 0;
    frame->dt = NDATA / FS;

    adc = FrAdcDataNew(frame, "RAMP", FS, NDATA, -64);
    for (i = 0; i < NDATA; i++)
        adc->data->dataD[i] = (double) (first + i);

    if (FrameWrite(frame, oFile) != FR_OK)
        return 1;
    FrameFree(frame);
    return 0;
}

int main(void)
{
    FrFile *oFile;

    FrLibSetLvl(0);

    oFile = FrFileONew("test_gap.gwf", 0);
    if (oFile == NULL || write_frame(oFile, 0, 0) || write_frame(oFile, 8, 1)) {
        fprintf(stderr, "cannot write test_gap.gwf: %s\n", FrErrorGetHistory());
        return 1;
    }
    FrFileOEnd(oFile);

    printf("wrote test_gap.gwf: channel RAMP at %g Hz, frames at GPS %d and %d\n", FS, GPS, GPS + 8);
    return 0;
}
