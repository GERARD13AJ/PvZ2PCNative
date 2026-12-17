using System.IO;

namespace Pvz2Pc.Launcher;

/* Local exchanges between the two balances of the game's own pp.dat.
 *
 * Object 1 (coins -> gems): the player gives coins and receives gems.
 * Object 2 (gems -> coins): the player gives gems and receives coins.
 *
 * pp.dat is RTON. The two balances are stored as varints under the short keys
 * "c" (coins) and "g" (gems). The game writes them as:
 *
 *     0x90 0x01 <key> 0x24 <varint>
 *
 * This helper only rewrites those two varints. It does not touch the store,
 * the OBB, the purchase driver or any other save field. The write is atomic
 * (spend and gain are replaced together in one temporary file that replaces
 * pp.dat) and a unique backup copy is kept first. */
public static class SaveExchange
{
    private const byte CoinsKey = (byte)'c';
    private const byte GemsKey = (byte)'g';

    /* Object 1: coin -> gem exchange. Returns the new (coins, gems). */
    public static (long Coins, long Gems) Exchange(string ppPath, long coinCost, long gemGain) =>
        ExchangeCore(ppPath, CoinsKey, coinCost, GemsKey, gemGain);

    /* Object 2: gem -> coin exchange. Returns the new (coins, gems). */
    public static (long Coins, long Gems) ExchangeGemsForCoins(string ppPath, long gemCost, long coinGain) =>
        ExchangeCore(ppPath, GemsKey, gemCost, CoinsKey, coinGain);

    private static (long Coins, long Gems) ExchangeCore(
        string ppPath, byte spendKey, long spendAmount, byte gainKey, long gainAmount)
    {
        if (spendAmount <= 0 || gainAmount <= 0)
            throw new ArgumentOutOfRangeException(nameof(spendAmount), "El cambio debe ser positivo.");

        byte[] data = File.ReadAllBytes(ppPath);
        int coinsOffset = FindValueOffset(data, CoinsKey);
        int gemsOffset = FindValueOffset(data, GemsKey);
        if (coinsOffset < 0 || gemsOffset < 0)
            throw new InvalidDataException("No se encontraron las monedas y gemas en pp.dat.");

        long coins = ReadValue(data, coinsOffset, out int coinsEnd);
        long gems = ReadValue(data, gemsOffset, out int gemsEnd);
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

        string backup = ppPath + ".bak-exchange-" + DateTime.Now.ToString("yyyyMMdd-HHmmss");
        int suffix = 0;
        while (File.Exists(backup))
        {
            suffix++;
            backup = ppPath + ".bak-exchange-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + suffix;
        }
        File.Copy(ppPath, backup, overwrite: false);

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

        string temp = ppPath + ".tmp-exchange";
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
        return (newCoins, newGems);
    }

    private static int FindValueOffset(byte[] data, byte key)
    {
        for (int i = 0; i + 3 <= data.Length; i++)
        {
            if (data[i] == 0x90 && data[i + 1] == 0x01 && data[i + 2] == key)
                return i + 3;
        }
        return -1;
    }

    /* RTON integer tags: 0x21 = 0, 0x22 = 1 byte, 0x23 = 2 bytes,
     * 0x24 = varint. The game writes a zero balance as 0x21. */
    private static long ReadValue(byte[] data, int offset, out int end)
    {
        if (offset >= data.Length)
            throw new InvalidDataException("Valor no válido en pp.dat.");
        byte tag = data[offset];
        switch (tag)
        {
            case 0x21:
                end = offset + 1;
                return 0;
            case 0x22:
                if (offset + 2 > data.Length) break;
                end = offset + 2;
                return (sbyte)data[offset + 1];
            case 0x23:
                if (offset + 3 > data.Length) break;
                end = offset + 3;
                return BitConverter.ToInt16(data, offset + 1);
            case 0x24:
                return ReadVarint(data, offset + 1, out end);
        }
        throw new InvalidDataException("Tipo de valor no soportado en pp.dat.");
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
        if (value == 0) return [0x21];
        var bytes = new List<byte>(11) { 0x24 };
        do
        {
            byte b = (byte)(value & 0x7F);
            value >>= 7;
            if (value != 0) b |= 0x80;
            bytes.Add(b);
        } while (value != 0);
        return bytes.ToArray();
    }
}
