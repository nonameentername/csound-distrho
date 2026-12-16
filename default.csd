<CsoundSynthesizer>
<CsOptions>
-+rtmidi=NULL -M0 -Q0 -n -d
</CsOptions>
<CsInstruments>
sr = 44100
ksmps = 32
nchnls = 2
nchnls_i = 2
0dbfs = 1

massign 0, 1

instr 1
    iFreq cpsmidi
    iAmp ampmidi 0.25
    kVol chnget "V"
    aEnv madsr 0.01, 0.1, 0.7, 0.2
    aSig oscili iAmp * aEnv * kVol, iFreq
    outs aSig, aSig
endin

instr 99
    kVol chnget "V"
    aInL, aInR ins
    outs aInL * kVol, aInR * kVol
endin

</CsInstruments>
<CsScore>
i99 0 z
</CsScore>
</CsoundSynthesizer>
