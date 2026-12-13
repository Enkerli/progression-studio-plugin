#pragma once
/*
 * The Enkerli suite library folder, for ProgGenie's page to keep its saves in.
 *
 * Every desktop plugin of the suite keeps its saves in one shared folder,
 * one envelope file per item in items/ (music-suite docs/LIBRARY_SPEC.md §3),
 * found the same way as midicurator-plugin's Source/SuiteLibrary.h and
 * music-suite's plugins/consort-dpf/core/SuiteLibrary.hpp:
 *
 *   macOS    ~/Library/Application Support/Enkerli/Library
 *   Linux    $XDG_DATA_HOME/enkerli/library, else ~/.local/share/enkerli/library
 *   Windows  %APPDATA%\Enkerli\Library
 *   ENKERLI_LIBRARY_DIR, when set, wins.
 *
 * ProgGenie only adds: save() writes one new file for a progression the
 * page saved (app "proggenie"), and never replaces, changes or removes a file
 * that is there. The page sends enkerliLibrarySave {file, text}; the answer is
 * enkerliLibrarySaved {file, ok, error?} (apps/progression-studio/src/App.jsx).
 */
#include <juce_core/juce_core.h>

namespace enkerli::suitelib
{

inline juce::String env (const char* name)
{
    return juce::SystemStats::getEnvironmentVariable (name, {});
}

/** The library folder (it may not exist). An invalid File when no home is known. */
inline juce::File libraryDir()
{
    const auto over = env ("ENKERLI_LIBRARY_DIR");
    if (over.isNotEmpty() && juce::File::isAbsolutePath (over))
        return juce::File (over);
   #if JUCE_WINDOWS
    const auto appdata = env ("APPDATA");
    return appdata.isEmpty() ? juce::File() : juce::File (appdata).getChildFile ("Enkerli").getChildFile ("Library");
   #elif JUCE_MAC
    const auto home = env ("HOME");
    return home.isEmpty() ? juce::File()
                          : juce::File (home).getChildFile ("Library/Application Support/Enkerli/Library");
   #else
    const auto xdg = env ("XDG_DATA_HOME");
    if (xdg.isNotEmpty() && juce::File::isAbsolutePath (xdg))
        return juce::File (xdg).getChildFile ("enkerli").getChildFile ("library");
    const auto home = env ("HOME");
    return home.isEmpty() ? juce::File() : juce::File (home).getChildFile (".local/share/enkerli/library");
   #endif
}

inline juce::File itemsDir()
{
    const auto d = libraryDir();
    return d == juce::File() ? d : d.getChildFile ("items");
}

/** The same rule the writer uses: letters, digits, '.', '-', '_', ending in .json, no leading dot. */
inline bool safeFileName (const juce::String& name)
{
    if (name.length() < 6 || name.length() > 120 || name.startsWithChar ('.') || ! name.endsWith (".json"))
        return false;
    if (name.contains (".."))
        return false;
    return name.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_");
}

inline juce::String text (const juce::var& o, const char* key)
{
    const auto v = o.getProperty (key, {});
    return v.isString() ? v.toString() : juce::String();
}

/**
 * Writes a new item for the page: {file, ok, error?}. Only a library item
 * that says ProgGenie made it, under a safe name that isn't taken. The
 * write goes to a temporary file first, so a half-written item never shows.
 */
inline juce::var save (const juce::String& name, const juce::String& body)
{
    auto* out = new juce::DynamicObject();
    out->setProperty ("file", name);
    const auto fail = [&] (const juce::String& why) { out->setProperty ("ok", false); out->setProperty ("error", why); return juce::var (out); };

    if (! safeFileName (name))
        return fail ("not a library file name");
    const auto parsed = juce::JSON::parse (body);
    if (text (parsed, "envelope") != "enkerli-library-item" || text (parsed, "app") != "proggenie")
        return fail ("not a ProgGenie library item");
    const auto dir = itemsDir();
    if (dir == juce::File())
        return fail ("no home folder to keep the library in");
    if (! dir.isDirectory() && ! dir.createDirectory().wasOk())
        return fail ("couldn't make " + dir.getFullPathName());
    const auto f = dir.getChildFile (name);
    if (f.exists())
        return fail ("the library already has " + name);
    const auto tmp = dir.getChildFile ("." + name + ".part");
    if (! tmp.replaceWithText (body, false, false, "\n"))
        return fail ("couldn't write " + f.getFullPathName());
    if (f.exists() || ! tmp.moveFileTo (f))
    {
        tmp.deleteFile();
        return fail (f.exists() ? "the library already has " + name : "couldn't write " + f.getFullPathName());
    }
    out->setProperty ("ok", true);
    return juce::var (out);
}

} // namespace enkerli::suitelib
