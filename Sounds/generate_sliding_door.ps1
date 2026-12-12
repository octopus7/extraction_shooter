$ErrorActionPreference = 'Stop'
# Standalone WAV synthesis; no Unreal Editor dependencies or asset generation.
Add-Type -TypeDefinition @'
using System;
using System.IO;
public static class QuietSlidingDoorSound {
    static double Ease(double x) {
        x = Math.Max(0, Math.Min(1, x));
        return x*x*(3-2*x);
    }

    static double Tap(double t, double hz, double decay, double grain) {
        if (t <= 0) return 0;
        double phase = 2*Math.PI*hz*t;
        return Ease(t/.0016) * Math.Exp(-t/decay)
            * (Math.Sin(phase) + .38*Math.Sin(2.46*phase) + .17*Math.Sin(4.19*phase)
               + 1.8*grain*Math.Exp(-t/.012));
    }

    public static void Render(string path, double duration, bool closing) {
        const int rate = 48000;
        int count = (int)(duration * rate);
        var random = new Random(closing ? 871 : 872);
        double air = 0, track = 0, bass = 0, phase = 0, travel = 0, peak = 0;
        double drift = 0, hp = 1-Math.Exp(-2*Math.PI*35/rate);
        var samples = new double[count];
        for (int i=0; i<count; i++) {
            double t = (double)i / rate;
            double left = duration - t;
            double p = t/duration;
            double speed = Ease((t-.018)/.122) * Ease((left-.045)/.155);
            double noise = random.NextDouble()*2-1;
            air += .42*(noise-air);
            track += .095*(air-track);
            bass += .021*(track-bass);
            // Rollers pass over the rail at the panel's instantaneous speed.
            travel += 2*Math.PI*(closing ? 34 : 42)*speed/rate;
            double roller = 1 + .14*Math.Sin(travel) + .08*Math.Sin(.46*travel);
            double rail = (track-bass)*roller + .49*bass;
            double hiss = air-track;
            double seal = closing ? Ease((p-.53)/.28)*Ease((left-.03)/.11)
                                  : Ease(t/.023)*Math.Exp(-t/.108);
            // The motor sits behind the moving panel, with different load in each direction.
            double pitch = closing ? 295-92*p : 202+127*p;
            phase += 2*Math.PI*(pitch+speed*(closing ? 80 : 126))/rate;
            double motor = Math.Sin(phase+.17*Math.Sin(travel*.32))+.25*Math.Sin(2*phase);
            double v = speed*(.67*rail + .060*motor + .102*hiss) + .22*seal*hiss;
            // A soft release when opening and a more definite double catch when closing.
            v += (closing ? .051 : .129)*Tap(t-.026,332,.014,hiss);
            v += (closing ? .042 : .090)*Tap(t-.047,166,.025,track);
            v += (closing ? .202 : .128)*Tap(.092-left,104,.030,track);
            v += (closing ? .111 : .035)*Tap(.052-left,409,.012,hiss);
            double panel = Math.Tanh(3*v)*Ease(t/.006);
            drift += hp*(panel-drift);
            samples[i] = (panel-drift)*Ease((left-1.0/rate)/.021);
            peak = Math.Max(peak, Math.Abs(samples[i]));
        }
        using (var writer = new BinaryWriter(File.Create(path))) {
            writer.Write(System.Text.Encoding.ASCII.GetBytes("RIFF")); writer.Write(36 + count*2);
            writer.Write(System.Text.Encoding.ASCII.GetBytes("WAVEfmt ")); writer.Write(16);
            writer.Write((short)1); writer.Write((short)1); writer.Write(rate); writer.Write(rate*2);
            writer.Write((short)2); writer.Write((short)16);
            writer.Write(System.Text.Encoding.ASCII.GetBytes("data")); writer.Write(count*2);
            // Keep the same source ceiling and leave per-door gain to the game.
            foreach (double sample in samples) {
                writer.Write((short)Math.Round(sample/peak*Math.Pow(10, -9.0/20)*32767));
            }
        }
    }
}
'@
[QuietSlidingDoorSound]::Render((Join-Path $PSScriptRoot 'SlidingDoor_Open.wav'), 0.6, $false)
[QuietSlidingDoorSound]::Render((Join-Path $PSScriptRoot 'SlidingDoor_Close.wav'), 0.75, $true)
