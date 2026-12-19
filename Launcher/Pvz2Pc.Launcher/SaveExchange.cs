using System.IO;

namespace Pvz2Pc.Launcher;

/* Local exchanges between the two balances of the game's own pp.dat.
 *
 * Object 1 (coins -> gems): the player gives coins and receives gems.
 * Object 2 (gems -> coins): the player gives gems and receives coins.
 *
 * pp.dat is RTON. In the real save the two balances are integer values under
 * the short keys "c" (coins) and "g" (gems). The game writes large balances as
 * 0x20 (signed int32), zero as 0x21, and older saves used 0x24 (varint). All
 * accepted integer tags are listed in ReadValue. Non-integer tags are rejected.
 *
 * This helper only rewrites those two values. The write is atomic (both
 * replacements are written into a unique temporary file that then replaces
 * pp.dat) and a unique backup copy is kept first. After the move the result is
 * read back and compared; if the check fails the backup is restored. */
public sealed record ExchangeResult(long OldCoins, long OldGems, long Coins, long Gems, string BackupPath);

public static class SaveExchange
{
    /* The game stores both balances as signed 32-bit integers. A value above
     * this limit wraps to a negative number in the game and shows as 0. */
    public const long MaxBalance = int.MaxValue;

    private const byte CoinsKey = (byte)'c';
    private const byte GemsKey = (byte)'g';

    /* Object 1: coin -> gem exchange. Returns the new (coins, gems). */
    public static (long Coins, long Gems) Exchange(string ppPath, long coinCost, long gemGain)
    {
        ExchangeResult result = ExchangeWithDetails(ppPath, coinCost, gemGain);
        return (result.Coins, result.Gems);
    }

    /* Object 2: gem -> coin exchange. Returns the new (coins, gems). */
    public static (long Coins, long Gems) ExchangeGemsForCoins(string ppPath, long gemCost, long coinGain)
    {
        ExchangeResult result = ExchangeGemsForCoinsWithDetails(ppPath, gemCost, coinGain);
        return (result.Coins, result.Gems);
    }

    public static ExchangeResult ExchangeWithDetails(string ppPath, long coinCost, long gemGain) =>
        ExchangeCore(ppPath, CoinsKey, coinCost, GemsKey, gemGain);

    public static ExchangeResult ExchangeGemsForCoinsWithDetails(string ppPath, long gemCost, long coinGain) =>
        ExchangeCore(ppPath, GemsKey, gemCost, CoinsKey, coinGain);

    private static ExchangeResult ExchangeCore(
        string ppPath, byte spendKey, long spendAmount, byte gainKey, long gainAmount)
    {
        if (spendAmount <= 0 || gainAmount <= 0)
            throw new ArgumentOutOfRangeException(nameof(spendAmount), "El cambio debe ser positivo.");
        if (spendAmount > MaxBalance || gainAmount > MaxBalance)
            throw new ArgumentOutOfRangeException(nameof(spendAmount), "El cambio no puede superar 2.147.483.647.");

        byte[] data = File.ReadAllBytes(ppPath);
        int coinsOffset = FindUniqueValueOffset(data, CoinsKey);
        int gemsOffset = FindUniqueValueOffset(data, GemsKey);
        if (coinsOffset < 0 || gemsOffset < 0)
            throw new InvalidDataException("No se encontraron las monedas y gemas en pp.dat.");

        long coins = ReadValue(data, coinsOffset, out int coinsEnd);
        long gems = ReadValue(data, gemsOffset, out int gemsEnd);
        if (!(coinsEnd <= gemsOffset || gemsEnd <= coinsOffset))
            throw new InvalidDataException("Los saldos están solapados o dañados en pp.dat.");
        if (coins < 0 || gems < 0)
            throw new InvalidOperationException("El saldo de monedas o gemas es negativo. Repara pp.dat antes de cambiar.");
        if (coins > MaxBalance || gems > MaxBalance)
            throw new InvalidOperationException("El saldo de monedas o gemas supera el máximo del juego. Repara pp.dat antes de cambiar.");
        long spendBalance = spendKey == CoinsKey ? coins : gems;
        string spendName = spendKey == CoinsKey ? "monedas" : "gemas";
        if (spendBalance < spendAmount)
            throw new InvalidOperationException("No hay " + spendName + " suficientes.");

        long newCoins, newGems;
        try
        {
            checked
            {
                newCoins = coins + (gainKey == CoinsKey ? gainAmount : 0) - (spendKey == CoinsKey ? spendAmount : 0);
                newGems = gems + (gainKey == GemsKey ? gainAmount : 0) - (spendKey == GemsKey ? spendAmount : 0);
            }
        }
        catch (OverflowException)
        {
            throw new InvalidOperationException("El saldo resultante no es válido.");
        }
        if (newCoins < 0 || newGems < 0)
            throw new InvalidOperationException("El saldo resultante sería negativo.");
        if (newCoins > MaxBalance || newGems > MaxBalance)
            throw new InvalidOperationException("El saldo resultante supera el máximo del juego (2.147.483.647). Baja las cantidades del cambio.");

        string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss");
        string backup = ppPath + ".bak-exchange-" + stamp;
        int suffix = 0;
        while (File.Exists(backup))
        {
            suffix++;
            backup = ppPath + ".bak-exchange-" + stamp + "-" + suffix;
        }
        File.Copy(ppPath, backup, overwrite: false);
        if (!File.Exists(backup) || new FileInfo(backup).Length != data.Length)
            throw new IOException("No se pudo verificar la copia de seguridad de pp.dat.");

        /* Replace the later value first so the earlier offset stays valid;
         * both replacements are written in one temporary file. */
        var replacements = new List<(int Offset, int End, byte[] Bytes)>
        {
            (coinsOffset, coinsEnd, EncodeValue(newCoins)),
            (gemsOffset, gemsEnd, EncodeValue(newGems))
        };
        replacements.Sort((a, b) => b.Offset.CompareTo(a.Offset));

        var output = new List<byte>(data);
        foreach (var (offset, end, bytes) in replacements)
        {
            output.RemoveRange(offset, end - offset);
            output.InsertRange(offset, bytes);
        }

        string temp = ppPath + ".tmp-exchange-" + Guid.NewGuid().ToString("N");
        try
        {
            File.WriteAllBytes(temp, output.ToArray());
            File.Move(temp, ppPath, overwrite: true);
        }
        finally
        {
            if (File.Exists(temp))
                File.Delete(temp);
        }

        bool verified;
        try
        {
            byte[] written = File.ReadAllBytes(ppPath);
            long checkCoins = ReadValue(written, FindUniqueValueOffset(written, CoinsKey), out _);
            long checkGems = ReadValue(written, FindUniqueValueOffset(written, GemsKey), out _);
            verified = checkCoins == newCoins && checkGems == newGems &&
                       checkCoins >= 0 && checkGems >= 0 &&
                       checkCoins <= MaxBalance && checkGems <= MaxBalance;
        }
        catch (Exception)
        {
            verified = false;
        }
        if (!verified)
        {
            bool restored;
            try
            {
                string restoreTemp = ppPath + ".tmp-restore-" + Guid.NewGuid().ToString("N");
                try
                {
                    File.Copy(backup, restoreTemp, overwrite: false);
                    File.Move(restoreTemp, ppPath, overwrite: true);
                }
                finally
                {
                    if (File.Exists(restoreTemp))
                        File.Delete(restoreTemp);
                }
                restored = true;
            }
            catch (Exception)
            {
                restored = false;
            }
            throw new InvalidDataException(restored
                ? "La verificación del cambio falló; se restauró pp.dat desde la copia de seguridad."
                : "La verificación del cambio falló y no se pudo restaurar pp.dat. Usa la copia: " + backup);
        }
        return new ExchangeResult(coins, gems, newCoins, newGems, backup);
    }

    /* The literal key encoding 0x90 0x01 <char> must appear exactly once.
     * Rejecting a duplicate or missing key avoids editing the wrong field in a
     * damaged or unexpected save. */
    private static int FindUniqueValueOffset(byte[] data, byte key)
    {
        int found = -1;
        for (int i = 0; i + 3 <= data.Length; i++)
        {
            if (data[i] == 0x90 && data[i + 1] == 0x01 && data[i + 2] == key)
            {
                if (found >= 0)
                    throw new InvalidDataException("La clave '" + (char)key + "' aparece más de una vez en pp.dat; el archivo es ambiguo.");
                found = i + 3;
            }
        }
        return found;
    }

    /* RTON integer tags used by the PvZ2 files (see tools/rton_dump.py):
     * 0x08 int8, 0x0A uint8, 0x10 int16, 0x12 uint16, 0x20 int32 (signed),
     * 0x21 int32 zero, 0x24/0x28 varint, 0x25 zigzag, 0x26 uint32,
     * 0x27 uint32 zero. 0x22 and 0x23 are float32 / 0.0 in this format, so
     * they are rejected instead of being read as integers. */
    private static long ReadValue(byte[] data, int offset, out int end)
    {
        if (offset < 0 || offset >= data.Length)
            throw new InvalidDataException("Valor no válido en pp.dat.");
        byte tag = data[offset];
        switch (tag)
        {
            case 0x08:
                Require(data, offset, 2);
                end = offset + 2;
                return (sbyte)data[offset + 1];
            case 0x09:
            case 0x0B:
            case 0x11:
            case 0x13:
            case 0x21:
            case 0x27:
                end = offset + 1;
                return 0;
            case 0x0A:
                Require(data, offset, 2);
                end = offset + 2;
                return data[offset + 1];
            case 0x10:
                Require(data, offset, 3);
                end = offset + 3;
                return BitConverter.ToInt16(data, offset + 1);
            case 0x12:
                Require(data, offset, 3);
                end = offset + 3;
                return BitConverter.ToUInt16(data, offset + 1);
            case 0x20:
                Require(data, offset, 5);
                end = offset + 5;
                return BitConverter.ToInt32(data, offset + 1);
            case 0x24:
            case 0x28:
                return ReadVarint(data, offset + 1, out end);
            case 0x25:
            {
                long zigzag = ReadVarint(data, offset + 1, out end);
                return (zigzag >> 1) ^ -(zigzag & 1);
            }
            case 0x26:
                Require(data, offset, 5);
                end = offset + 5;
                return BitConverter.ToUInt32(data, offset + 1);
        }
        throw new InvalidDataException("Tipo de valor no admitido para un saldo en pp.dat (0x" + tag.ToString("x2") + ").");
    }

    private static void Require(byte[] data, int offset, int length)
    {
        if (offset + length > data.Length)
            throw new InvalidDataException("Valor truncado en pp.dat.");
    }

    private static long ReadVarint(byte[] data, int offset, out int end)
    {
        long value = 0;
        int shift = 0;
        int i = offset;
        while (i < data.Length && shift < 63)
        {
            byte b = data[i++];
            value |= (long)(b & 0x7F) << shift;
            if ((b & 0x80) == 0)
            {
                end = i;
                return value;
            }
            shift += 7;
        }
        throw new InvalidDataException("Varint no válido en pp.dat.");
    }

    private static byte[] EncodeValue(long value)
    {
        if (value < 0) throw new ArgumentOutOfRangeException(nameof(value));
        if (value > MaxBalance) throw new ArgumentOutOfRangeException(nameof(value));
        if (value == 0) return [0x21];
        return [0x20, .. BitConverter.GetBytes((int)value)];
    }
}
