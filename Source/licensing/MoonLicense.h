#pragma once
// MOON AUDIO ENGINEERING — plug-in licensing (shared by all Moon plug-ins).
//
//  * A license is a small text file signed with the owner's private RSA-2048 key
//    (kept outside this repository). The plug-in carries only the public key,
//    so a license cannot be forged or edited.
//  * Each license is bound to one computer (its "computer code", derived from
//    the motherboard / Mac hardware UUID) and to one product.
//  * Without a license the plug-in runs fully for a trial period, counted from
//    its first start on this computer. The start date is kept in two places,
//    tied to the computer and checked for edits; turning the clock back does
//    not give days back.
//
// License file (UTF-8 text, any line order, extra lines ignored):
//     MOON AUDIO ENGINEERING LICENSE
//     product=VT4
//     name=Ivan Petrov
//     email=ivan@example.com
//     machine=ABCD-EFGH-JKLM-NPQR
//     issued=2026-12-05
//     sig=<hex>
// sig = (PKCS#1-v1.5-style block "00 01 FF..FF 00 'MAE1' SHA-256(payload)")^d mod n,
// payload = "MOONLIC1\nproduct=…\nname=…\nemail=…\nmachine=…\nissued=…\n".

#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>

namespace moonlic
{
    // Public key (e,n), hex. The matching private key is the owner's
    // MoonAudio_License_PRIVATE.key and never enters the source.
    inline const char* const kPublicKey = "10001,9e2b08f00ee2dba3decb504feb2771203bad59dcdbdce5156d9aef7181425afe82a566666761dccf26cbe7c4d0dc8f8853c0cdb05430d3afd094d9b34ab00af1cef5dda80ed365ec54dce8ffc4daa72ef8303b0d3a0d59989660d2b072a86cf2ab5615022d0240ff4c1304302dc134c52f8aac2fdd2021fae1d546a0118d3d6febdae4cc5691e6c7b0ace83c297a07d4a18376dbed778cae2427bcdeeca08bb92701807ad0e8cb18c7a7f0f7810f7950d244bee1e511d29c6f192acdb0e3e5c2c4fc7aded32d68bcc7643e220386ddf6da286e15f8762f1f12b7cbae2213055d81df21afcb2fb253a3e33f21dcf9f6a9289ee6eb3effd2d234d3dfbd5df3e1dd";

    inline juce::String vendorName() { return "Moon Audio Engineering"; }

    // ---- computer code --------------------------------------------------------
    inline juce::String rawMachineId()
    {
        auto id = juce::SystemStats::getUniqueDeviceID().trim();
        if (id.isEmpty())
            id = juce::SystemStats::getMachineIdentifiers (juce::SystemStats::MachineIdFlags::fileSystemId).joinIntoString ("|");
        if (id.isEmpty())
            id = juce::SystemStats::getComputerName();
        return id;
    }

    inline juce::String machineCodeFor (const juce::String& rawId)
    {
        static const char* alphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";   // no 0/O, 1/I
        const juce::SHA256 h (("moon-ae-machine|" + rawId).toUTF8());
        const auto bytes = h.getRawData();
        juce::String out;
        juce::uint64 acc = 0; int bits = 0, n = 0;
        for (size_t i = 0; i < bytes.getSize() && n < 16; ++i)
        {
            acc = (acc << 8) | (juce::uint8) bytes[i]; bits += 8;
            while (bits >= 5 && n < 16)
            {
                bits -= 5;
                out << alphabet[(acc >> bits) & 31];
                if (++n % 4 == 0 && n < 16) out << '-';
            }
        }
        return out;
    }

    inline const juce::String& machineCode()
    {
        static const juce::String code = machineCodeFor (rawMachineId());
        return code;
    }

    inline juce::String normaliseCode (juce::String s)
    {
        s = s.toUpperCase().retainCharacters ("23456789ABCDEFGHJKLMNPQRSTUVWXYZ");
        return s.length() == 16 ? s.substring (0, 4) + "-" + s.substring (4, 8) + "-" + s.substring (8, 12) + "-" + s.substring (12) : s;
    }

    // ---- license text ---------------------------------------------------------
    struct License
    {
        juce::String product, name, email, machine, issued, sig;

        juce::String payload() const
        {
            return "MOONLIC1\nproduct=" + product + "\nname=" + name + "\nemail=" + email
                 + "\nmachine=" + machine + "\nissued=" + issued + "\n";
        }

        juce::String toText() const
        {
            return "MOON AUDIO ENGINEERING LICENSE\nproduct=" + product + "\nname=" + name + "\nemail=" + email
                 + "\nmachine=" + machine + "\nissued=" + issued + "\nsig=" + sig + "\n";
        }

        static License parse (const juce::String& text)
        {
            License l;
            for (auto line : juce::StringArray::fromLines (text))
            {
                line = line.trim();
                const int eq = line.indexOfChar ('=');
                if (eq <= 0) continue;
                const auto k = line.substring (0, eq).trim().toLowerCase(), v = line.substring (eq + 1).trim();
                if (k == "product") l.product = v;
                else if (k == "name") l.name = v;
                else if (k == "email") l.email = v;
                else if (k == "machine") l.machine = normaliseCode (v);
                else if (k == "issued") l.issued = v;
                else if (k == "sig") l.sig = v.retainCharacters ("0123456789abcdefABCDEF");
            }
            return l;
        }
    };

    // the block that gets signed, as a hex string of exactly the modulus length
    inline juce::String paddedDigestHex (const juce::String& payload, int modulusBytes)
    {
        const auto digest = juce::SHA256 (payload.toUTF8()).toHexString();     // 64 hex chars
        const juce::String tail = "00" + juce::String ("4d414531") + digest;      // 00 'MAE1' H
        const int ffBytes = modulusBytes - 2 - tail.length() / 2;
        juce::String s ("0001");
        for (int i = 0; i < ffBytes; ++i) s << "ff";
        return s + tail;
    }

    inline bool parseKey (const juce::String& key, juce::BigInteger& expo, juce::BigInteger& mod)
    {
        const auto parts = juce::StringArray::fromTokens (key, ",", "");
        if (parts.size() != 2) return false;
        expo.parseString (parts[0].trim(), 16); mod.parseString (parts[1].trim(), 16);
        return ! expo.isZero() && mod.getHighestBit() > 1000;
    }

    inline bool signatureValid (const License& l, const char* publicKey = kPublicKey)
    {
        juce::BigInteger e, n;
        if (! parseKey (publicKey, e, n) || l.sig.isEmpty()) return false;
        juce::BigInteger s; s.parseString (l.sig, 16);
        if (s.isZero() || s.compareAbsolute (n) >= 0) return false;
        const int nBytes = (n.getHighestBit() + 8) / 8;
        juce::BigInteger m (s); m.exponentModulo (e, n);
        juce::BigInteger want; want.parseString (paddedDigestHex (l.payload(), nBytes), 16);
        return m == want;
    }

    // used by the License Maker (owner side only)
    inline juce::String sign (const License& l, const juce::String& privateKeyText)
    {
        juce::BigInteger d, n;
        for (auto line : juce::StringArray::fromLines (privateKeyText))
        {
            line = line.trim();
            if (line.startsWith ("d=")) d.parseString (line.substring (2), 16);
            if (line.startsWith ("n=")) n.parseString (line.substring (2), 16);
        }
        if (d.isZero() || n.getHighestBit() < 1000) return {};
        const int nBytes = (n.getHighestBit() + 8) / 8;
        juce::BigInteger m; m.parseString (paddedDigestHex (l.payload(), nBytes), 16);
        m.exponentModulo (d, n);
        return m.toString (16);
    }

    // ---- where things live ----------------------------------------------------
    inline juce::File vendorFolder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile (vendorName());
    }
    inline juce::File licenseFile (const juce::String& product) { return vendorFolder().getChildFile ("Licenses").getChildFile (product + ".moonlicense"); }

    // ---- status ---------------------------------------------------------------
    enum class Kind { trial, licensed, expired };

    struct Status
    {
        Kind kind = Kind::trial;
        int daysLeft = 0;
        juce::String licensee;
    };

    struct Product
    {
        juce::String id;          // "VT4"
        juce::String name;        // "Halden VT-4"
        int trialDays = 14;
    };

    class Manager
    {
    public:
        explicit Manager (Product p) : product (std::move (p)) {}

        // reads the license and the trial record; cheap (a few small files)
        Status refresh()
        {
            Status st;
            const auto f = licenseFile (product.id);
            if (f.existsAsFile())
            {
                const auto l = License::parse (f.loadFileAsString());
                if (check (l).isEmpty())
                {
                    st.kind = Kind::licensed; st.licensee = l.name;
                    publish (st); return st;
                }
            }
            st.daysLeft = trialDaysLeft (juce::Time::currentTimeMillis() / 1000);
            st.kind = st.daysLeft > 0 ? Kind::trial : Kind::expired;
            publish (st); return st;
        }

        // empty string = fine, otherwise a reason for the user
        juce::String check (const License& l) const
        {
            if (l.sig.isEmpty() || l.product.isEmpty()) return "This is not a Moon Audio Engineering license file.";
            if (! signatureValid (l)) return "The license file is damaged or has been edited.";
            if (l.product != product.id) return "This license is for another plug-in (" + l.product + ").";
            if (l.machine != machineCode()) return "This license is for another computer (" + l.machine + ").";
            return {};
        }

        // install a license from text (pasted or loaded); empty string = success
        juce::String install (const juce::String& text)
        {
            const auto l = License::parse (text);
            const auto why = check (l);
            if (why.isNotEmpty()) return why;
            const auto f = licenseFile (product.id);
            f.getParentDirectory().createDirectory();
            if (! f.replaceWithText (l.toText()))
                return "The license is valid but could not be saved to " + f.getFullPathName();
            refresh();
            return {};
        }

        const Product& info() const { return product; }

        // process-wide: true while the plug-in may process audio
        static std::atomic<bool>& allowedFlag() { static std::atomic<bool> a { true }; return a; }
        static bool allowed() { return allowedFlag().load (std::memory_order_relaxed); }

        // ---- trial record (two copies) -----------------------------------------
        int trialDaysLeft (juce::int64 now)
        {
            juce::int64 first = 0, last = 0; bool any = false, tampered = false;
            for (int where = 0; where < 2; ++where)
            {
                const auto txt = readRecord (where);
                if (txt.isEmpty()) continue;
                juce::int64 f = 0, l = 0;
                if (decode (txt, f, l)) { first = any ? std::min (first, f) : f; last = any ? std::max (last, l) : l; any = true; }
                else tampered = true;
            }
            if (! any)
            {
                if (tampered) return 0;              // a record exists but was edited
                first = last = now;
            }
            const juce::int64 effectiveNow = std::max (now, last);   // clock turned back: no days back
            last = effectiveNow;
            const auto rec = encode (first, last);
            writeRecord (0, rec); writeRecord (1, rec);
            const double used = (double) (effectiveNow - first) / 86400.0;
            return juce::jlimit (0, product.trialDays, (int) std::ceil ((double) product.trialDays - used));
        }

    private:
        juce::String mac (juce::int64 f, juce::int64 l) const
        {
            return juce::SHA256 (("moon-ae-trial|" + product.id + "|" + machineCode() + "|" + juce::String (f) + "|" + juce::String (l)).toUTF8())
                       .toHexString().substring (0, 24);
        }
        juce::String encode (juce::int64 f, juce::int64 l) const
        {
            return juce::String::toHexString (f) + "." + juce::String::toHexString (l) + "." + mac (f, l);
        }
        bool decode (const juce::String& s, juce::int64& f, juce::int64& l) const
        {
            const auto p = juce::StringArray::fromTokens (s.trim(), ".", "");
            if (p.size() != 3) return false;
            f = p[0].getHexValue64(); l = p[1].getHexValue64();
            return f > 0 && l >= f && p[2] == mac (f, l);
        }

        juce::File recordFile (int where) const
        {
            if (where == 0) return vendorFolder().getChildFile (product.id).getChildFile (".state");
           #if JUCE_MAC
            return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Preferences/.com.moonaudio." + product.id.toLowerCase() + ".cache");
           #else
            return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".config/.moonaudio-" + product.id.toLowerCase());
           #endif
        }
        juce::String regKey() const { return "HKEY_CURRENT_USER\\Software\\" + vendorName() + "\\" + product.id + "\\s"; }

        juce::String readRecord (int where) const
        {
           #if JUCE_WINDOWS
            if (where == 1) return juce::WindowsRegistry::getValue (regKey());
           #endif
            const auto f = recordFile (where);
            return f.existsAsFile() ? f.loadFileAsString() : juce::String();
        }
        void writeRecord (int where, const juce::String& rec) const
        {
           #if JUCE_WINDOWS
            if (where == 1) { juce::WindowsRegistry::setValue (regKey(), rec); return; }
           #endif
            const auto f = recordFile (where);
            f.getParentDirectory().createDirectory();
            f.replaceWithText (rec);
        }

        static void publish (const Status& st) { allowedFlag().store (st.kind != Kind::expired, std::memory_order_relaxed); }

        Product product;
    };
}
