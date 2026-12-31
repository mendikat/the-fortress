namespace Forge;

/// <summary>
/// Efectos de sonido sintetizados (originales) para el mezclador de Ken (KDMENG): WAVES.KWV,
/// 8 bits sin signo a 11025 Hz. Un sonido con bucle (repleng > 0) se repite sin fin (el ambiente).
/// </summary>
public static class Sounds
{
    const int Rate = 11025;

    sealed record Wave(string Name, float[] Data, int RepStart = 0, int RepLeng = 0);

    static readonly Random Rng = new(1234);
    static double N() => Rng.NextDouble() * 2 - 1;

    static float[] Make(double seconds, Func<double, double> f)
    {
        int n = (int)(seconds * Rate);
        var d = new float[n];
        for (int i = 0; i < n; i++) d[i] = (float)f((double)i / Rate);
        return d;
    }

    // filtros sencillos
    static float[] LowPass(float[] x, double cutoff)
    {
        double a = 1 - Math.Exp(-2 * Math.PI * cutoff / Rate), y = 0;
        var o = new float[x.Length];
        for (int i = 0; i < x.Length; i++) { y += a * (x[i] - y); o[i] = (float)y; }
        return o;
    }
    static float[] HighPass(float[] x, double cutoff)
    {
        var lp = LowPass(x, cutoff);
        var o = new float[x.Length];
        for (int i = 0; i < x.Length; i++) o[i] = x[i] - lp[i];
        return o;
    }
    static float[] BandPass(float[] x, double f0, double q)
    {
        // biquad de paso banda
        double w = 2 * Math.PI * f0 / Rate, alpha = Math.Sin(w) / (2 * q);
        double b0 = alpha, b2 = -alpha, a0 = 1 + alpha, a1 = -2 * Math.Cos(w), a2 = 1 - alpha;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        var o = new float[x.Length];
        for (int i = 0; i < x.Length; i++)
        {
            double y = (b0 * x[i] + b2 * x2 - a1 * y1 - a2 * y2) / a0;
            x2 = x1; x1 = x[i]; y2 = y1; y1 = y; o[i] = (float)y;
        }
        return o;
    }
    static float[] Mix(params (float[] s, double g)[] parts)
    {
        int n = parts.Max(p => p.s.Length);
        var o = new float[n];
        foreach (var (s, g) in parts) for (int i = 0; i < s.Length; i++) o[i] += (float)(s[i] * g);
        return o;
    }
    static float[] Env(float[] x, double attack, double decay)
    {
        var o = new float[x.Length];
        for (int i = 0; i < x.Length; i++)
        {
            double t = (double)i / Rate;
            double e = t < attack ? t / attack : Math.Exp(-(t - attack) / decay);
            o[i] = (float)(x[i] * e);
        }
        return o;
    }
    static float[] Noise(double sec) => Make(sec, t => N());
    static float[] Concat(params float[][] parts) => parts.SelectMany(p => p).ToArray();
    static float[] Silence(double sec) => new float[(int)(sec * Rate)];
    static float[] Normalize(float[] x, double peak = 0.95)
    {
        double m = x.Max(v => Math.Abs(v));
        if (m < 1e-6) return x;
        return x.Select(v => (float)(v / m * peak)).ToArray();
    }

    // un "grito" sintetizado: diente de sierra con la voz pasada por dos formantes
    static float[] Voice(double sec, double f0, double f1, double formA, double formB, double rough)
    {
        double ph = 0;
        var src = Make(sec, t =>
        {
            double f = f0 + (f1 - f0) * (t / sec);
            ph += f / Rate;
            double saw = 2 * (ph - Math.Floor(ph)) - 1;
            return saw + rough * N();
        });
        var v = Mix((BandPass(src, formA, 5), 1.0), (BandPass(src, formB, 6), 0.7), (LowPass(src, 400), 0.4));
        return Env(v, 0.02, sec * 0.45);
    }

    static float[] Twang(double pitch, double len)
    {
        // cuerda que se suelta: armónicos que caen deprisa + golpe de madera
        var s = Make(len, t => (Math.Sin(2 * Math.PI * pitch * t) + 0.5 * Math.Sin(2 * Math.PI * pitch * 2.01 * t) + 0.25 * Math.Sin(2 * Math.PI * pitch * 3.03 * t)) * Math.Exp(-t * 14));
        var thump = Env(LowPass(Noise(0.08), 900), 0.002, 0.02);
        var whoosh = Env(BandPass(Noise(len), 2500, 1.2), 0.01, 0.06);
        return Mix((s, 0.7), (thump, 1.2), (whoosh, 0.5));
    }

    static float[] Gunshot(double body, double len, double crack)
    {
        var n = Noise(len);
        var lo = Env(LowPass(n, body), 0.001, len * 0.25);
        var hi = Env(HighPass(n, 2000), 0.0005, 0.02 * crack);
        var boom = Make(len, t => Math.Sin(2 * Math.PI * (60 + 80 * Math.Exp(-t * 30)) * t) * Math.Exp(-t * 18));
        return Mix((lo, 1.0), (hi, 0.8 * crack), (boom, 0.9));
    }

    static float[] Explosion(double len)
    {
        var n = Noise(len);
        var rumble = Env(LowPass(LowPass(n, 300), 200), 0.005, len * 0.35);
        var crack = Env(LowPass(n, 2500), 0.001, 0.06);
        var boom = Make(len, t => Math.Sin(2 * Math.PI * (35 + 60 * Math.Exp(-t * 8)) * t) * Math.Exp(-t * 4));
        return Mix((rumble, 1.6), (crack, 0.7), (boom, 1.0));
    }

    static float[] Tone(double sec, double f, double decay, double harm = 0.3) =>
        Make(sec, t => (Math.Sin(2 * Math.PI * f * t) + harm * Math.Sin(2 * Math.PI * f * 2 * t)) * Math.Exp(-t / decay) * Math.Min(1, t * 400));

    static float[] Arp(double[] freqs, double step, double decay) =>
        Mix(freqs.Select((f, i) => (Concat(Silence(i * step), Tone(step * 3 + decay, f, decay)), 0.6)).ToArray());

    static float[] Grind(double len, double pitch)
    {
        // piedra/hierro que se arrastra: ruido grave modulado a tirones
        var n = Noise(len);
        var g = LowPass(n, pitch);
        var o = new float[g.Length];
        for (int i = 0; i < g.Length; i++)
        {
            double t = (double)i / Rate;
            double am = 0.6 + 0.4 * Math.Sin(2 * Math.PI * 13 * t + Math.Sin(t * 37) * 2);
            double e = Math.Min(1, t / 0.05) * Math.Min(1, (len - t) / 0.15);
            o[i] = (float)(g[i] * am * e);
        }
        var clank = Concat(Silence(len - 0.12), Env(BandPass(Noise(0.25), 600, 3), 0.002, 0.07));
        return Mix((o, 1.0), (clank, 0.8));
    }

    static float[] Ambient(double len)
    {
        // mazmorra: rumor grave, corriente de aire y alguna gota; con fundido en los extremos para el bucle
        var n = Noise(len);
        var rumble = LowPass(LowPass(n, 90), 60);
        var wind = BandPass(Noise(len), 500, 0.8);
        var o = new float[n.Length];
        for (int i = 0; i < n.Length; i++)
        {
            double t = (double)i / Rate;
            double ww = 0.35 + 0.25 * Math.Sin(2 * Math.PI * t / len) + 0.15 * Math.Sin(2 * Math.PI * 3 * t / len);
            o[i] = (float)(rumble[i] * 2.2 + wind[i] * ww * 0.25);
        }
        foreach (double at in new[] { 0.7, 2.3, 3.1, 4.6 })
        {
            int s = (int)(at * Rate);
            var drip = Make(0.25, t => Math.Sin(2 * Math.PI * (1400 - 600 * t * 4) * t) * Math.Exp(-t * 28));
            for (int i = 0; i < drip.Length && s + i < o.Length; i++) o[s + i] += drip[i] * 0.25f;
        }
        // bucle sin salto: mezcla el final con el principio
        int fade = Rate / 2;
        for (int i = 0; i < fade; i++)
        {
            double k = (double)i / fade;
            o[i] = (float)(o[i] * k + o[o.Length - fade + i] * (1 - k));
        }
        return o.Take(o.Length - fade).ToArray();
    }

    static float[] Wind(double len)
    {
        // exterior: viento que sube y baja, con silbidos, y algún grillo lejano; bucle sin salto
        var low = LowPass(LowPass(Noise(len), 250), 200);
        var hiss = LowPass(BandPass(Noise(len), 600, 0.8), 900);
        var o = new float[low.Length];
        for (int i = 0; i < o.Length; i++)
        {
            double t = (double)i / Rate;
            double g = 0.45 + 0.3 * Math.Sin(2 * Math.PI * t / len) + 0.2 * Math.Sin(2 * Math.PI * 2 * t / len + 1.3);
            double cr = Math.Sin(2 * Math.PI * 4200 * t) * Math.Max(0, Math.Sin(2 * Math.PI * 18 * t)) * (Math.Sin(2 * Math.PI * 3 * t / len) > 0.7 ? 1 : 0);
            o[i] = (float)(low[i] * 1.6 * g + hiss[i] * g * g * 0.1);
        }
        int fade = Rate / 2;
        for (int i = 0; i < fade; i++)
        {
            double k = (double)i / fade;
            o[i] = (float)(o[i] * k + o[o.Length - fade + i] * (1 - k));
        }
        return o.Take(o.Length - fade).ToArray();
    }

    /// <summary>Eco de cripta (Schroeder: cuatro peines y dos pasatodo); alarga el sonido con la cola.</summary>
    static float[] Reverb(float[] x, double wet, double tail, double fb = 0.78)
    {
        int n = x.Length + (int)(tail * Rate);
        var dry = new double[n];
        for (int i = 0; i < x.Length; i++) dry[i] = x[i];
        var rev = new double[n];
        foreach (int d in new[] { 327, 409, 453, 482 })
        {
            var buf = new double[d]; int p = 0; double lp = 0;
            for (int i = 0; i < n; i++)
            {
                double y = buf[p];
                lp += 0.45 * (y - lp);                 // las paredes se comen los agudos
                buf[p] = dry[i] + lp * fb;
                p = (p + 1) % d;
                rev[i] += y * 0.25;
            }
        }
        foreach (int d in new[] { 55, 19 })
        {
            var buf = new double[d]; int p = 0;
            for (int i = 0; i < n; i++)
            {
                double b = buf[p], y = -rev[i] + b;
                buf[p] = rev[i] + b * 0.5;
                p = (p + 1) % d;
                rev[i] = y;
            }
        }
        var o = new float[n];
        for (int i = 0; i < n; i++) o[i] = (float)(dry[i] + rev[i] * wet);
        return o;
    }

    /// <summary>Losa de piedra que se arrastra, como la tapa de una tumba, y el golpe sordo al final.</summary>
    static float[] Tomb(double len, double pitch)
    {
        var body = LowPass(LowPass(Noise(len), pitch), pitch * 1.2);
        var scrape = BandPass(Noise(len), pitch * 3, 2.5);
        var o = new float[body.Length];
        double v = 0;
        for (int i = 0; i < o.Length; i++)
        {
            double t = (double)i / Rate;
            v = (v + N() * 0.02) * 0.995;              // roce a tirones
            double am = Math.Clamp(0.55 + v * 4 + 0.25 * Math.Sin(2 * Math.PI * 3.1 * t + Math.Sin(t * 5.3) * 2), 0.1, 1.2);
            double e = Math.Min(1, t / 0.25) * Math.Min(1, (len - t) / 0.2);
            o[i] = (float)((body[i] * 1.8 + scrape[i] * 0.5) * am * e + 0.25 * Math.Sin(2 * Math.PI * 38 * t) * e);
        }
        var thud = Mix((Make(0.7, t => Math.Sin(2 * Math.PI * (46 + 40 * Math.Exp(-t * 12)) * t) * Math.Exp(-t * 7)), 1.0),
                       (Env(LowPass(Noise(0.4), 2000), 0.002, 0.08), 0.35));
        var all = Mix((o, 1.0), (Concat(Silence(len - 0.06), thud), 0.9));
        return Reverb(all, 0.5, 1.3, 0.82);
    }

    /// <summary>Disparo a la cabeza: crujido de hueso y golpe seco.</summary>
    static float[] Headshot()
    {
        var crunch = Env(BandPass(Noise(0.25), 1800, 1.2), 0.001, 0.035);
        var crack = Env(HighPass(Noise(0.05), 3000), 0.0005, 0.008);
        var thump = Make(0.3, t => Math.Sin(2 * Math.PI * (90 + 70 * Math.Exp(-t * 30)) * t) * Math.Exp(-t * 14));
        var splat = Concat(Silence(0.05), Env(LowPass(Noise(0.2), 700), 0.005, 0.05));
        return Reverb(Mix((crunch, 1.0), (crack, 0.8), (thump, 0.9), (splat, 0.6)), 0.3, 0.5);
    }

    // ------------------------------------------------------------------ piezas de terror

    /// <summary>Comprime con tanh: sube lo flojo sin que lo fuerte reviente.</summary>
    static float[] Soft(float[] x, double drive)
    {
        double m = Math.Max(1e-6, x.Max(v => Math.Abs(v)));
        return x.Select(v => (float)Math.Tanh(v / m * drive)).ToArray();
    }

    /// <summary>Metal frotado con arco: resonancias inarmónicas muy estrechas que crecen y se apagan, con la nota cayendo.</summary>
    static float[] BowedMetal(double len, double f, double glide = -0.06)
    {
        var src = Noise(len);
        var o = new float[src.Length];
        foreach (var (r, g) in new[] { (1.0, 1.0), (2.32, 0.6), (3.87, 0.45), (5.41, 0.3), (1.007, 0.8) })
        {
            // resonador de Q muy alta con la frecuencia deslizándose
            double y1 = 0, y2 = 0;
            for (int i = 0; i < src.Length; i++)
            {
                double t = (double)i / Rate, fr = f * r * (1 + glide * t / len);
                double w = 2 * Math.PI * fr / Rate, rr = 0.9993;
                double y = src[i] * 0.02 + 2 * rr * Math.Cos(w) * y1 - rr * rr * y2;
                y2 = y1; y1 = y; o[i] += (float)(y * g);
            }
        }
        for (int i = 0; i < o.Length; i++)
        {
            double t = (double)i / Rate;
            o[i] *= (float)(Math.Pow(Math.Sin(Math.PI * t / len), 1.6) * (0.75 + 0.25 * Math.Sin(2 * Math.PI * 0.7 * t)));
        }
        return Normalize(o, 1.0);
    }

    /// <summary>Murmullo de ultratumba ininteligible: una voz grave que cambia de vocal a golpes de sílaba (sin ruido: no sisea).</summary>
    static float[] Whisper(double len, int seed)
    {
        var rng = new Random(seed);
        double ph = 0, f0 = 95 + rng.NextDouble() * 30;
        var src = Make(len, t =>
        {
            double f = f0 * (1 + 0.06 * Math.Sin(2 * Math.PI * 0.8 * t) + 0.02 * Math.Sin(2 * Math.PI * 6 * t));
            ph += f / Rate;
            return 2 * (ph - Math.Floor(ph)) - 1;
        });
        var o = new float[src.Length];
        double[] fa = { 500, 700, 350, 600, 450, 300 }, fb = { 900, 1100, 800, 1000, 750, 650 };
        int syl = (int)(Rate * 0.2);
        for (int s0 = 0; s0 < src.Length; s0 += syl)
        {
            int k = rng.Next(fa.Length), m = Math.Min(syl, src.Length - s0);
            var seg = src.Skip(s0).Take(m).ToArray();
            var v = Mix((BandPass(seg, fa[k], 4), 1.0), (BandPass(seg, fb[k], 5), 0.6));
            double loud = rng.NextDouble() < 0.25 ? 0.15 : 0.5 + rng.NextDouble() * 0.5;
            for (int q = 0; q < m; q++) o[s0 + q] = (float)(v[q] * loud * Math.Sin(Math.PI * q / m));
        }
        o = LowPass(LowPass(o, 1500), 1800);
        for (int i = 0; i < o.Length; i++) { double t = (double)i / Rate; o[i] *= (float)(Math.Min(1, t / 0.3) * Math.Min(1, (len - t) / 0.4)); }
        return Normalize(o, 1.0);
    }

    /// <summary>Aullido / lamento lejano: voz que sube, tiembla y se arrastra hacia abajo.</summary>
    static float[] Howl(double len, double f0, double peak, double form)
    {
        double ph = 0;
        var src = Make(len, t =>
        {
            double u = t / len;
            double f = u < 0.3 ? f0 + (peak - f0) * Math.Sin(Math.PI / 2 * u / 0.3) : peak - (peak - f0 * 0.7) * Math.Pow((u - 0.3) / 0.7, 1.5);
            f *= 1 + 0.012 * Math.Sin(2 * Math.PI * 5.5 * t);
            ph += f / Rate;
            return Math.Sin(2 * Math.PI * ph) + 0.35 * Math.Sin(4 * Math.PI * ph) + 0.15 * N();
        });
        var v = Mix((BandPass(src, form, 2), 1.0), (src, 0.3));
        for (int i = 0; i < v.Length; i++) { double t = (double)i / Rate; v[i] *= (float)(Math.Min(1, t / 0.4) * Math.Min(1, (len - t) / (len * 0.5))); }
        return Normalize(v, 1.0);
    }

    /// <summary>Bisagra oxidada: chirrido a tirones (roce que se pega y se suelta).</summary>
    static float[] Creak(double len, double f0, double f1)
    {
        var o = new float[(int)(len * Rate)];
        double t = 0, f = f0;
        var rng = new Random((int)(f0 * 10));
        while (t < len)
        {
            double u = t / len;
            f = f0 + (f1 - f0) * u + Math.Sin(u * 17) * 25;
            int s0 = (int)(t * Rate);
            // cada "tirón" es un pulso resonante corto
            double res = 900 + 600 * Math.Sin(u * 9);
            for (int q = 0; q < 140 && s0 + q < o.Length; q++)
                o[s0 + q] += (float)(Math.Sin(2 * Math.PI * res * q / Rate) * Math.Exp(-q / 25.0) * (0.6 + 0.4 * rng.NextDouble()));
            t += 1.0 / f * (0.8 + 0.4 * rng.NextDouble());
        }
        for (int i = 0; i < o.Length; i++) { double tt = (double)i / Rate; o[i] *= (float)(Math.Min(1, tt / 0.05) * Math.Min(1, (len - tt) / 0.1) * (0.5 + 0.5 * Math.Sin(Math.PI * tt / len))); }
        return Normalize(BandPass(o, 1100, 0.8), 1.0);
    }

    /// <summary>Cadenas que se arrastran: eslabones metálicos golpeando, a ritmo irregular.</summary>
    static float[] Chains(double len, int seed)
    {
        var rng = new Random(seed);
        var o = new float[(int)(len * Rate)];
        for (double t = 0.05; t < len - 0.2; t += 0.04 + rng.NextDouble() * 0.12)
        {
            double f = 2200 + rng.NextDouble() * 2600;
            var c = Make(0.18, q => (Math.Sin(2 * Math.PI * f * q) + 0.5 * Math.Sin(2 * Math.PI * f * 1.53 * q)) * Math.Exp(-q * 40));
            int s0 = (int)(t * Rate); double g = 0.3 + 0.7 * rng.NextDouble();
            for (int q = 0; q < c.Length && s0 + q < o.Length; q++) o[s0 + q] += (float)(c[q] * g);
        }
        for (int i = 0; i < o.Length; i++) { double t = (double)i / Rate; o[i] *= (float)Math.Sin(Math.PI * t / len); }
        return Normalize(o, 1.0);
    }

    /// <summary>Voz de criatura: la de Voice, una octava más grave mezclada, con gruñido (modulación rápida) y distorsión.</summary>
    static float[] Demon(double sec, double f0, double f1, double formA, double formB, double rough, double growl)
    {
        var a = Voice(sec, f0, f1, formA, formB, rough);
        var b = Voice(sec, f0 * 0.5, f1 * 0.45, formA * 0.7, formB * 0.75, rough * 1.5);
        var o = Mix((a, 0.7), (b, 1.0));
        for (int i = 0; i < o.Length; i++)
        {
            double t = (double)i / Rate;
            o[i] = (float)Math.Tanh(o[i] * 3 * (0.55 + 0.45 * Math.Sin(2 * Math.PI * growl * t + Math.Sin(t * 23))));
        }
        return o;
    }

    /// <summary>
    /// Música de fondo (original), 56 s en bucle: sin acordes, solo inquietud. Un bordón grave que bate contra
    /// su semitono, un racimo disonante que respira, metal frotado, susurros, una caja de música desafinada,
    /// un latido que va y viene, golpes sordos lejanos y, muy al fondo, un lamento.
    /// </summary>
    static float[] Music(double len)
    {
        int n = (int)(len * Rate), extra = 5 * Rate;
        var o = new double[n + extra];
        void Add(double at, float[] x, double g) { int s0 = (int)(at * Rate); for (int i = 0; i < x.Length; i++) o[(s0 + i) % o.Length] += x[i] * g; }

        // bordón: re grave contra mi bemol (segunda menor) → un batido lento y mareante; crece y decrece
        double p1 = 0, p2 = 0, p3 = 0;
        var drone = new float[n];
        for (int i = 0; i < n; i++)
        {
            double t = (double)i / Rate, sw = 0.55 + 0.45 * Math.Sin(2 * Math.PI * t / len * 3 - 1);
            p1 += 36.71 / Rate; p2 += 38.89 * (1 + 0.003 * Math.Sin(t * 0.7)) / Rate; p3 += 73.42 * 1.003 / Rate;
            drone[i] = (float)(((2 * (p1 - Math.Floor(p1)) - 1) + (2 * (p2 - Math.Floor(p2)) - 1) * 0.8 + Math.Sin(2 * Math.PI * p3) * 0.5) * sw);
        }
        var dl = LowPass(LowPass(drone, 220), 300);
        for (int i = 0; i < n; i++) o[i] += dl[i] * 0.5;

        // racimo disonante (re, sol sostenido -tritono-, la, si bemol) en la zona media; el filtro se abre y se cierra
        double[] cl = { 146.83, 207.65, 220.0, 233.08, 311.13 };
        var ph = new double[cl.Length * 2];
        var pad = new float[n];
        for (int i = 0; i < n; i++)
        {
            double t = (double)i / Rate, sum = 0;
            for (int v = 0; v < ph.Length; v++)
            {
                double f = cl[v % cl.Length] * (v < cl.Length ? 0.997 : 1.004) * (1 + 0.004 * Math.Sin(t * (0.3 + v * 0.07)));
                ph[v] += f / Rate;
                sum += 2 * (ph[v] - Math.Floor(ph[v])) - 1;
            }
            pad[i] = (float)(sum * 0.1);
        }
        double y = 0;
        for (int i = 0; i < n; i++)
        {
            double t = (double)i / Rate;
            double cut = 250 + 700 * Math.Pow(0.5 + 0.5 * Math.Sin(2 * Math.PI * t / len * 2 + 2), 2);
            y += (1 - Math.Exp(-2 * Math.PI * cut / Rate)) * (pad[i] - y);
            o[i] += y * (0.35 + 0.35 * Math.Sin(2 * Math.PI * t / len * 2 + 2.5));
        }

        // metal frotado
        Add(3, BowedMetal(7, 311, -0.08), 0.35);
        Add(17, BowedMetal(6, 466, 0.05), 0.28);
        Add(30, BowedMetal(8, 207, -0.1), 0.38);
        Add(45, BowedMetal(6, 622, -0.04), 0.22);

        // susurros
        Add(9, Whisper(2.6, 11), 0.16);
        Add(24, Whisper(3.2, 22), 0.14);
        Add(38, Whisper(2.2, 33), 0.17);
        Add(51, Whisper(2.8, 44), 0.13);

        // caja de música desafinada que se va frenando (la cuerda se acaba)
        double[] mel = { 587.33, 554.37, 587.33, 698.46, 659.25, 466.16, 440.0, 415.30, 440.0, 349.23, 329.63, 293.66 };
        double at0 = 33, step = 0.55;
        for (int k = 0; k < mel.Length; k++)
        {
            double f = mel[k] * 2 * (1 + 0.012 * Math.Sin(k * 1.9)) * (1 - 0.004 * k);
            Add(at0, Make(2.2, t => (Math.Sin(2 * Math.PI * f * t) + 0.3 * Math.Sin(2 * Math.PI * f * 4.07 * t) * Math.Exp(-t * 8)) * Math.Exp(-t * 2.2) * Math.Min(1, t * 800)), 0.09);
            at0 += step; step *= 1.07;
        }

        // latido: aparece a mitad del bucle, se acelera un poco y se apaga
        for (double at = 12; at < 30; )
        {
            double u = (at - 12) / 18, g = Math.Sin(Math.PI * u);
            foreach (double dt in new[] { 0.0, 0.26 })
                Add(at + dt, Make(0.7, t => Math.Sin(2 * Math.PI * (45 + 25 * Math.Exp(-t * 20)) * t) * Math.Exp(-t * 7) * Math.Min(1, t * 500)), (dt == 0 ? 0.45 : 0.3) * g);
            at += 1.5 - 0.5 * u;
        }

        // golpes sordos lejanos, como una puerta enorme en otra parte del castillo
        foreach (double at in new[] { 0.5, 27.0, 42.5 })
            Add(at, Mix((Make(3, t => Math.Sin(2 * Math.PI * (32 + 30 * Math.Exp(-t * 6)) * t) * Math.Exp(-t * 1.6)), 1.0),
                        (Env(LowPass(Noise(1.0), 400), 0.005, 0.25), 0.4)), 0.5);

        // lamento al fondo
        Add(20, Howl(4.5, 260, 420, 700), 0.08);
        Add(48, Howl(3.8, 200, 330, 600), 0.07);

        // eco de catedral y vuelta al principio
        var wet = Reverb(o.Select(v => (float)v).ToArray(), 0.6, 0, 0.86);
        var r = new float[n];
        for (int i = 0; i < wet.Length; i++) r[i % n] += wet[i];
        return Soft(r, 1.6);
    }

    public static void Build(string path)
    {
        var w = new List<Wave>
        {
            new("XBOW", Normalize(Reverb(Twang(150, 0.4), 0.45, 1.0, 0.82))),
            new("JXBOW", Normalize(Reverb(Twang(110, 0.35), 0.45, 1.0, 0.82), 0.75)),
            new("PISTOL", Normalize(Reverb(Mix((Gunshot(1800, 0.35, 1.3), 1.0), (Env(BandPass(Noise(0.03), 3500, 4), 0.0005, 0.006), 0.6)), 0.5, 1.3, 0.83))),
            new("SHOTGUN", Normalize(Reverb(Mix((Gunshot(900, 0.6, 1.4), 1.0), (Concat(Silence(0.5), Env(BandPass(Noise(0.07), 1500, 3), 0.002, 0.02), Silence(0.09), Env(BandPass(Noise(0.09), 1100, 3), 0.002, 0.03)), 0.5)), 0.5, 1.5, 0.84))),
            new("MG", Normalize(Reverb(Gunshot(1400, 0.16, 1.1), 0.35, 0.5))),
            new("ROCKET", Normalize(Reverb(Mix((Env(BandPass(Noise(0.9), 900, 0.7), 0.03, 0.45), 1.0), (Gunshot(500, 0.3, 0.5), 0.8), (Env(LowPass(Noise(0.9), 300), 0.05, 0.4), 0.6)), 0.3, 0.8))),
            new("EXPLODE", Normalize(Soft(Reverb(Explosion(1.8), 0.6, 2.0, 0.85), 2.0))),
            new("THROW", Normalize(Env(BandPass(Noise(0.3), 1200, 1.5), 0.05, 0.08), 0.6)),
            new("FUSE", Normalize(LowPass(Make(0.5, t => (Rng.NextDouble() < 0.004 ? N() : 0) * Math.Exp(-t * 3)), 2000), 0.5)),
            new("RELOAD", Normalize(Reverb(Concat(Env(BandPass(Noise(0.06), 3000, 4), 0.001, 0.015), Silence(0.12), Env(BandPass(Noise(0.08), 1800, 3), 0.001, 0.02)), 0.2, 0.3), 0.8)),
            new("EMPTY", Normalize(Env(BandPass(Noise(0.05), 2500, 5), 0.001, 0.01), 0.6)),
            new("BOLTHIT", Normalize(Reverb(Mix((Env(LowPass(Noise(0.15), 1200), 0.001, 0.03), 1), (Tone(0.15, 320, 0.04), 0.4)), 0.3, 0.4), 0.7)),
            new("HEADSHOT", Normalize(Mix((Headshot(), 1.0), (Concat(Silence(0.08), Reverb(Demon(0.5, 110, 60, 500, 900, 0.5, 40), 0.4, 0.6)), 0.5)))),
            new("DOOR", Normalize(Mix((Tomb(1.3, 160), 1.0), (Reverb(Creak(1.1, 70, 40), 0.5, 0.8), 0.45)), 0.9)),
            new("PORTON", Normalize(Mix((Tomb(2.8, 100), 1.0), (Reverb(Creak(2.4, 55, 28), 0.6, 1.2), 0.5), (Concat(Silence(0.6), Howl(2.2, 90, 120, 400)), 0.12)))),
            new("SECRETDR", Normalize(Mix((Tomb(1.9, 120), 1.0), (Concat(Silence(0.3), Whisper(1.6, 7)), 0.25)), 0.9)),
            new("CHEST", Normalize(Mix((Tomb(0.8, 200), 0.6), (Reverb(Creak(0.7, 90, 50), 0.4, 0.6), 0.4), (Concat(Silence(0.7), Reverb(Arp(new[] { 622.0, 587, 880 }, 0.12, 0.4), 0.5, 1.0)), 0.5)))),
            new("PIECE", Normalize(Reverb(Mix((Arp(new[] { 293.66, 349.23, 415.30, 587.33 }, 0.14, 0.5), 1.0), (BowedMetal(1.6, 415, -0.05), 0.4)), 0.55, 1.5), 0.8)),
            new("PICKUP", Normalize(Arp(new[] { 880.0, 1320 }, 0.05, 0.08), 0.6)),
            new("HEALTH", Normalize(Arp(new[] { 440.0, 554, 659 }, 0.07, 0.15), 0.7)),
            new("SHIELD", Normalize(Make(0.9, t => (Math.Sin(2 * Math.PI * 520 * t) + 0.6 * Math.Sin(2 * Math.PI * 1307 * t) + 0.3 * Math.Sin(2 * Math.PI * 2290 * t)) * Math.Exp(-t * 4)), 0.8)),
            new("POWERUP", Normalize(Make(1.0, t => Math.Sin(2 * Math.PI * (300 + 900 * t) * t) * (0.6 + 0.4 * Math.Sin(t * 60)) * Math.Exp(-t * 1.5)), 0.7)),
            new("SECRET", Normalize(Reverb(Mix((Arp(new[] { 466.16, 440, 659.25, 622.25 }, 0.16, 0.5), 1.0), (Whisper(1.4, 5), 0.3)), 0.55, 1.5), 0.8)),
            new("WEAPON", Normalize(Concat(Env(BandPass(Noise(0.05), 1500, 3), 0.001, 0.02), Silence(0.05), Env(BandPass(Noise(0.07), 900, 3), 0.001, 0.03)), 0.7)),
            new("JPAIN", Normalize(Reverb(Demon(0.4, 150, 95, 600, 1000, 0.4, 35), 0.35, 0.6), 0.85)),
            new("JDEATH", Normalize(Reverb(Mix((Demon(1.4, 190, 45, 650, 1050, 0.5, 28), 1.0), (Concat(Silence(0.9), Env(LowPass(Noise(0.4), 500), 0.003, 0.08)), 0.5)), 0.45, 1.3))),
            new("JALERT", Normalize(Reverb(Demon(0.7, 90, 130, 550, 950, 0.35, 45), 0.4, 0.8), 0.85)),
            new("PHURT", Normalize(Voice(0.25, 210, 160, 750, 1250, 0.3), 0.8)),
            new("PDEATH", Normalize(Reverb(Mix((Voice(1.4, 220, 70, 700, 1150, 0.35), 1.0), (Concat(Silence(0.5), Whisper(2.5, 99)), 0.4), (Make(3, t => Math.Sin(2 * Math.PI * 36.7 * t) * Math.Exp(-t * 0.8)), 0.5)), 0.6, 2.0))),
            new("JUMP", Normalize(Env(LowPass(Noise(0.12), 500), 0.005, 0.04), 0.4)),
            new("LAND", Normalize(Env(LowPass(Noise(0.15), 300), 0.001, 0.04), 0.6)),
            new("LOCKED", Normalize(Reverb(Concat(Env(BandPass(Noise(0.1), 700, 4), 0.001, 0.03), Silence(0.08), Env(BandPass(Noise(0.1), 650, 4), 0.001, 0.03)), 0.3, 0.5), 0.8)),
        };
        // pasos: pisadas en piedra (talón y roce de la suela, con el eco de la galería) y en tierra con grava (exteriores)
        for (int k = 0; k < 4; k++)
        {
            double sf = 95 + k * 9, lp = 380 + k * 60;
            var heel = Env(LowPass(Noise(0.09), lp), 0.001, 0.022);
            var thump = Make(0.12, t => Math.Sin(2 * Math.PI * (sf + 40 * Math.Exp(-t * 60)) * t) * Math.Exp(-t * 38));
            var scuff = Concat(Silence(0.035 + k * 0.006), Env(BandPass(Noise(0.07), 1500 + k * 180, 1.2), 0.008, 0.02));
            w.Add(new("STEP" + (k + 1), Normalize(Reverb(Mix((heel, 1.0), (thump, 0.8), (scuff, 0.22)), 0.22, 0.35, 0.6), 0.55)));
        }
        for (int k = 0; k < 3; k++)
        {
            var rng = new Random(70 + k);
            var g = new float[(int)(0.16 * Rate)];
            for (int q = 0; q < 14; q++)
            {
                int s0 = (int)(rng.NextDouble() * 0.11 * Rate); double ga = 0.3 + rng.NextDouble() * 0.7;
                for (int u = 0; u < 160 && s0 + u < g.Length; u++) g[s0 + u] += (float)(N() * ga * Math.Exp(-u / 30.0));
            }
            var crunch = BandPass(g, 1100 + k * 150, 0.9);
            var soft = Env(LowPass(Noise(0.1), 300), 0.002, 0.03);
            w.Add(new("GSTEP" + (k + 1), Normalize(Mix((crunch, 0.7), (soft, 1.0)), 0.5)));
        }
        // cuchillo: el tajo en el aire, la carne y el acero contra la piedra
        w.Add(new("KNIFE", Normalize(Make(0.22, t => N() * Math.Sin(Math.PI * t / 0.22) * Math.Sin(Math.PI * t / 0.22)).Pipe(x => BandPass(x, 1800, 1.4)), 0.6)));
        w.Add(new("KNIFEHIT", Normalize(Reverb(Mix((Env(LowPass(Noise(0.25), 600), 0.002, 0.05), 1.0), (Concat(Silence(0.03), Env(BandPass(Noise(0.2), 900, 2), 0.005, 0.06)), 0.7),
                                         (Make(0.2, t => Math.Sin(2 * Math.PI * (110 - 200 * t) * t) * Math.Exp(-t * 20)), 0.6)), 0.3, 0.4), 0.9)));
        w.Add(new("KNIFEWALL", Normalize(Reverb(Make(0.4, t => (Math.Sin(2 * Math.PI * 2650 * t) + 0.6 * Math.Sin(2 * Math.PI * 4120 * t) + 0.4 * Math.Sin(2 * Math.PI * 1730 * t)) * Math.Exp(-t * 18)), 0.35, 0.5), 0.7)));
        // tesla: zumbido eléctrico continuo con chasquidos (en bucle mientras se dispara) y el chispazo del impacto
        {
            var hum = Make(1.0, t => (Math.Sin(2 * Math.PI * 110 * t) * 0.5 + Math.Sin(2 * Math.PI * 220 * t) * 0.35 + Math.Sign(Math.Sin(2 * Math.PI * 55 * t)) * 0.25) * (0.8 + 0.2 * Math.Sin(2 * Math.PI * 9 * t)));
            var rng = new Random(9);
            var crk = new float[hum.Length];
            for (int k = 0; k < 26; k++)
            {
                int s0 = rng.Next(hum.Length - 400); double g = 0.4 + rng.NextDouble() * 0.6;
                for (int q = 0; q < 300; q++) crk[s0 + q] += (float)(N() * g * Math.Exp(-q / 60.0));
            }
            var loop = Mix((LowPass(hum, 1800), 0.7), (BandPass(crk, 2400, 0.9), 1.0));
            w.Add(new("TESLA", Normalize(loop, 0.8), 0, loop.Length));
        }
        w.Add(new("ZAP", Normalize(Reverb(Mix((Env(BandPass(Noise(0.25), 2600, 0.8), 0.001, 0.04), 1.0), (Make(0.25, t => Math.Sign(Math.Sin(2 * Math.PI * (180 - 400 * t) * t)) * Math.Exp(-t * 14)), 0.4)), 0.3, 0.4), 0.75)));

        // sustos lejanos que el juego suelta al azar cada 15-35 s
        w.Add(new("SCARE1", Normalize(Reverb(Howl(3.5, 240, 400, 750), 0.7, 2.5, 0.86), 0.8)));       // lamento
        w.Add(new("SCARE2", Normalize(Reverb(Whisper(2.4, 77), 0.5, 1.5, 0.84), 0.7)));              // susurro
        w.Add(new("SCARE3", Normalize(Reverb(Chains(2.2, 5), 0.6, 2.0, 0.85), 0.7)));               // cadenas
        w.Add(new("SCARE4", Normalize(Reverb(Mix((Voice(1.3, 420, 300, 900, 1600, 0.25), 1.0), (Voice(1.3, 433, 290, 1000, 1700, 0.25), 0.6)), 0.75, 3.0, 0.87), 0.8)));  // grito lejano
        w.Add(new("SCARE5", Normalize(Reverb(Mix((Creak(2.0, 45, 30), 0.8), (Concat(Silence(1.9), Tomb(0.5, 140)), 0.6)), 0.6, 2.0, 0.85), 0.75)));  // puerta en otra parte

        var amb = Normalize(Ambient(6.0), 0.5);
        w.Add(new("AMBIENT", amb, 0, amb.Length));
        var wind = Normalize(Wind(7.0), 0.5);
        w.Add(new("WIND", wind, 0, wind.Length));
        var music = Normalize(Music(56.0), 0.9);
        w.Add(new("MUSIC", music, 0, music.Length));

        for (int k = 0; k < w.Count; k++) w[k] = Clean(w[k]);

        // la canción que se esté leyendo del disco: FORT.C va rellenando este bucle (RINGSIZ) mientras suena
        w.Add(new("STREAM", new float[131072], 0, 131072));

        // copias en WAV para escucharlas (tools/forge/out/sonidos)
        string wavDir = Path.Combine(Path.GetDirectoryName(Path.GetDirectoryName(path)!)!, "tools", "forge", "out", "sonidos");
        Directory.CreateDirectory(wavDir);
        foreach (var s in w) SaveWav(Path.Combine(wavDir, s.Name.ToLowerInvariant() + ".wav"), s.Data);

        using var f = new BinaryWriter(File.Create(path));
        f.Write(0); f.Write(w.Count);
        foreach (var s in w)
        {
            var name = new byte[16];
            System.Text.Encoding.ASCII.GetBytes(s.Name).CopyTo(name, 0);
            f.Write(name); f.Write(s.Data.Length); f.Write(s.RepStart); f.Write(s.RepLeng); f.Write(0);
        }
        foreach (var s in w)
            foreach (var v in s.Data) f.Write((byte)Math.Clamp((int)Math.Round(128 + v * 127), 1, 255));
        Console.WriteLine($"WAVES.KWV: {w.Count} sonidos, {w.Sum(s => s.Data.Length) / 1024} KB");
    }

    /// <summary>
    /// Quita lo que sisea: un paso bajo suave (a 11 kHz todo lo de arriba de 4 kHz es casi solo ruido) y,
    /// en los sonidos sin bucle, corta la cola del eco donde ya solo quedaría el granito de 8 bits, con un fundido.
    /// </summary>
    static Wave Clean(Wave w)
    {
        var d = LowPass(LowPass(w.Data, 4500), 5000);
        if (w.RepLeng > 0) return w with { Data = Normalize(d, w.Data.Max(v => Math.Abs(v))) };
        double peak = d.Max(v => Math.Abs(v)), thr = peak * 0.02;
        int win = Rate / 20, end = d.Length;
        // último tramo de 50 ms que todavía suena por encima del umbral
        for (int e = d.Length - win; e > 0; e -= win)
        {
            double m = 0; for (int i = e; i < e + win; i++) m = Math.Max(m, Math.Abs(d[i]));
            if (m > thr) { end = Math.Min(d.Length, e + win * 2); break; }
        }
        var o = d.Take(end).ToArray();
        int fade = Math.Min(o.Length / 3, Rate / 6);
        for (int i = 0; i < fade; i++) o[o.Length - 1 - i] *= (float)((double)i / fade);
        return w with { Data = Normalize(o, w.Data.Max(v => Math.Abs(v))) };
    }

    static void SaveWav(string path, float[] data)
    {
        using var f = new BinaryWriter(File.Create(path));
        f.Write("RIFF"u8); f.Write(36 + data.Length); f.Write("WAVE"u8);
        f.Write("fmt "u8); f.Write(16); f.Write((short)1); f.Write((short)1); f.Write(Rate); f.Write(Rate); f.Write((short)1); f.Write((short)8);
        f.Write("data"u8); f.Write(data.Length);
        foreach (var v in data) f.Write((byte)Math.Clamp((int)Math.Round(128 + v * 127), 1, 255));
    }
}

static class PipeExt
{
    public static TOut Pipe<TIn, TOut>(this TIn x, Func<TIn, TOut> f) => f(x);
}
