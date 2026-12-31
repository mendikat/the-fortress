namespace Forge;

/// <summary>
/// Las canciones grabadas (tools/forge/musica/*.wav, PCM de 16 bits) pasadas a lo que lee el juego:
/// 8 bits sin signo, mono, 22222 Hz y sin cabecera. No van en WAVES.KWV porque KDMENG no admite ondas de
/// más de 524288 muestras: FORT.EXE las lee del disco a trozos mientras suenan.
/// </summary>
public static class Music
{
    public const int Rate = 22222;   // lo que da de verdad una Sound Blaster al pedirle 22050 (1 MHz / 45)

    public static void Convert(string wav, string raw, double fadeOut)
    {
        var (src, rate) = ReadMono(wav);
        var d = Resample(src, rate);

        // volumen: el pico (percentil 99,95) casi a tope y un limitador suave para lo que se pase
        var mags = d.Select(Math.Abs).ToArray(); Array.Sort(mags);
        double g = 0.92 / Math.Max(1e-6, mags[(int)(mags.Length * 0.9995)]);
        int nf = (int)(fadeOut * Rate);
        var o = new byte[d.Length];
        for (int i = 0; i < d.Length; i++)
        {
            double v = d[i] * g, a = Math.Abs(v);
            if (a > 0.85) v = Math.Sign(v) * (0.85 + 0.14 * Math.Tanh((a - 0.85) / 0.14));
            int left = d.Length - 1 - i;
            if (left < nf) v *= left / (double)nf;
            o[i] = (byte)Math.Clamp((int)Math.Round(128 + v * 127), 1, 255);
        }
        File.WriteAllBytes(raw, o);
        double rms = Math.Sqrt(o.Average(b => (b - 128.0) * (b - 128.0))) / 127;
        Console.WriteLine($"{Path.GetFileName(raw)}: {o.Length / (double)Rate:F1} s, {o.Length / 1024} KB, RMS {20 * Math.Log10(rms):F1} dB");
    }

    static (float[] data, int rate) ReadMono(string path)
    {
        var b = File.ReadAllBytes(path);
        int ch = 0, rate = 0, bits = 0, pos = 12;
        while (pos + 8 <= b.Length)
        {
            string id = System.Text.Encoding.ASCII.GetString(b, pos, 4);
            int len = BitConverter.ToInt32(b, pos + 4); pos += 8;
            if (id == "fmt ") { ch = BitConverter.ToInt16(b, pos + 2); rate = BitConverter.ToInt32(b, pos + 4); bits = BitConverter.ToInt16(b, pos + 14); }
            if (id == "data")
            {
                if (bits != 16) throw new Exception($"{path}: hace falta un WAV de 16 bits");
                int n = Math.Min(len, b.Length - pos) / (2 * ch);
                var d = new float[n];
                for (int i = 0; i < n; i++)
                {
                    double s = 0;
                    for (int c = 0; c < ch; c++) s += BitConverter.ToInt16(b, pos + (i * ch + c) * 2);
                    d[i] = (float)(s / ch / 32768);
                }
                return (d, rate);
            }
            pos += len + (len & 1);
        }
        throw new Exception(path + ": no tiene sonido");
    }

    /// <summary>Remuestreo con seno cardinal enventanado; corta a 9,5 kHz para que no haya aliasing (siseo).</summary>
    static double[] Resample(float[] s, int rate)
    {
        int gcd = (int)System.Numerics.BigInteger.GreatestCommonDivisor(rate, Rate);
        int up = Rate / gcd, down = rate / gcd;
        const int Half = 48;
        double fc = 9500.0 / rate;
        var table = new double[up][];
        for (int p = 0; p < up; p++)
        {
            var t = table[p] = new double[Half * 2];
            double sum = 0;
            for (int k = 0; k < t.Length; k++)
            {
                double x = k - (Half - 1) - p / (double)up;
                double w = 0.5 + 0.5 * Math.Cos(Math.PI * Math.Clamp(x / Half, -1, 1));
                t[k] = (Math.Abs(x) < 1e-9 ? 2 * fc : Math.Sin(2 * Math.PI * fc * x) / (Math.PI * x)) * w;
                sum += t[k];
            }
            for (int k = 0; k < t.Length; k++) t[k] /= sum;
        }
        var o = new double[(long)s.Length * up / down];
        Parallel.For(0, o.Length, i =>
        {
            long at = (long)i * down; int c = (int)(at / up); var t = table[at % up];
            double v = 0;
            for (int k = 0; k < t.Length; k++) { int j = c - (Half - 1) + k; if ((uint)j < (uint)s.Length) v += s[j] * t[k]; }
            o[i] = v;
        });
        return o;
    }
}
