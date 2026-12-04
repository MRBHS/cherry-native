package dev.nxnative.android;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.Map;

public final class EvolvedImportJvmTest {
    private static final String ZELDA = "0400486024DEC000", POKOPIA = "0400A3A01EE4C000";
    private static int checks;

    private static void check(boolean value, String name) {
        if (!value) throw new AssertionError(name);
        checks++;
        System.out.println("OK " + name);
    }

    public static void main(String[] args) throws Exception {
        File root = new File(args[0]);
        Profile profile = Profile.of(ZELDA);
        String chain = BuildConfig.NX_DMSH_VK_CHAIN;
        File f = PackFindJvmTest.pack(new File(root, "Pasta com espaços e ação/android-pack"),
                ZELDA, "aa", chain, profile.shaderInputs, false);
        check(PackFind.best(List.of(f), ZELDA, false, p -> p.unfinishedModule()) != null, "official pack on Unicode path");
        check(PackFind.best(List.of(f), POKOPIA, false, p -> null) == null, "other title rejected");
        File lib = Pack.libraryOf(f);
        check(lib != null, "official library path");
        check(!BuildConfig.NX_DMSH_VK_ABI.equals(ShaderLibs.header(lib).abi), "independent header check detects incompatible ABI");
        Files.delete(new File(lib.getParentFile(), "inputs.tsv").toPath());
        Files.write(lib.toPath(), new byte[12]);
        check(ShaderLibs.header(lib) == null && Pack.libraryProblem(f, ZELDA) != null, "truncated library with no stamp");
        Files.delete(lib.toPath());
        check(Pack.libraryProblem(f, ZELDA) != null, "missing library");
        Files.delete(new File(f, "main.android.key").toPath());
        check(Pack.read(f).unfinishedModule().equals("main"), "missing rewrite key");
        Files.delete(new File(f, "main.patched.bin").toPath());
        try {
            Pack.read(f);
            throw new AssertionError("missing patched module accepted");
        } catch (IOException expected) {
            check(expected.getMessage().contains("main.patched.bin"), "missing patched module rejected");
        }

        File dest = new File(root, "installed/" + ZELDA);
        PackFindJvmTest.write(new File(dest, "keep"), "original");
        PackFindJvmTest.write(new File(dest + ".partial", "keep"), "interrupted");
        PackZip.recover(dest);
        check(Files.readString(new File(dest, "keep").toPath()).equals("original"), "interrupted import preserves installed file");

        File want = new File(root, "profile/shader_map.tsv"), have = new File(root, "split/shader_map.tsv");
        PackFindJvmTest.write(want, "a\t0\tvertex\t111\tromfs\nb\t1\tpixel\t222\tromfs\n");
        PackFindJvmTest.write(new File(want.getParentFile(), "pso_pairs.tsv"), "111\t222\n");
        PackFindJvmTest.write(have, "y\t4\tpixel\t222\tromfs\nz\t2\tvertex\t111\tromfs\n");
        check(SelectedShaderMap.matches(want, have, List.of("111")), "merged map with moved records and required pair");
        PackFindJvmTest.write(have, "z\t2\tvertex\t111\tromfs\n");
        check(!SelectedShaderMap.matches(want, have, List.of("111")), "missing paired shader rejected");
        PackFindJvmTest.write(have, "z\t2\tcompute\t111\tromfs\ny\t4\tpixel\t222\tromfs\n");
        check(!SelectedShaderMap.matches(want, have, List.of("111")), "changed shader stage rejected");

        long version = 655360;
        Map<String, String> ids = Profile.of(POKOPIA).buildMap().get(version);
        File base = new File(root, "pokemon base"), separated = new File(root, "pokemon separado"), merged = new File(root, "pokemon mesclado");
        dump(base, "base", ids);
        dump(separated, "base", Map.of("main", "00".repeat(16)));
        dump(separated, "updates/" + version, ids);
        dump(merged, "base", ids);
        check(DumpLayout.find(base).version == 0 && DumpLayout.find(base).error == null, "base directory with known build");
        check(DumpLayout.find(separated).version == version && DumpLayout.find(separated).error == null, "separate update overrides base");
        check(DumpLayout.find(merged).version == 0 && DumpLayout.find(merged).build == version, "merged update matches module IDs");
        dump(separated, "updates/720896", Map.of("main", "11".repeat(16)));
        check(DumpLayout.find(separated).version == version, "unknown newer update ignored");
        PackFindJvmTest.write(new File(separated, "updates/" + version + "/exefs/sdk"), new byte[96]);
        check(DumpLayout.find(separated).error != null, "conflicting module rejected");
        Files.delete(new File(merged, "base/exefs/subsdk0").toPath());
        check(DumpLayout.find(merged).error != null, "missing required module rejected");

        if (args.length == 3) {
            File game = new File(args[1]), actual = new File(args[2]).getCanonicalFile();
            var candidates = PackFind.candidates(null, null, game, ZELDA, game.getParentFile());
            check(candidates.contains(actual), "real PC pack discovered beside NUP");
            var selected = PackFind.best(candidates, ZELDA, true,
                    p -> p.unfinishedModule() != null ? p.unfinishedModule() : BuildCheck.build(p, game).message);
            check(selected != null && selected.dir.getCanonicalFile().equals(actual)
                    && selected.tier == PackFind.READY, "real PC pack selected READY by official launcher");
            Pack p = Pack.read(actual);
            ShaderLibs.Header h = ShaderLibs.header(p.library());
            check(p.version.equals("131072") && p.titleId.equals(ZELDA) && h != null && h.game.equals(ZELDA)
                    && h.abi.equals(BuildConfig.NX_DMSH_VK_ABI) && h.vkChain.equals(chain)
                    && h.inputs.equals(profile.shaderInputs), "real pack identity, version, ABI and inputs");
        }
        System.out.println("Passed " + checks + " checks");
    }

    private static void dump(File root, String version, Map<String, String> ids) throws IOException {
        File v = new File(root, version);
        PackFindJvmTest.write(new File(v, "exefs/main.npdm"), npdm(POKOPIA));
        PackFindJvmTest.write(new File(v, "romfs/synthetic"), "fixture");
        for (var module : ids.entrySet()) {
            byte[] nso = new byte[96];
            nso[0] = 'N'; nso[1] = 'S'; nso[2] = 'O'; nso[3] = '0';
            byte[] id = java.util.HexFormat.of().parseHex(module.getValue());
            System.arraycopy(id, 0, nso, 64, id.length);
            PackFindJvmTest.write(new File(v, "exefs/" + module.getKey()), nso);
        }
    }

    private static byte[] npdm(String title) {
        var b = java.nio.ByteBuffer.allocate(256).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        b.put(0, new byte[]{'M', 'E', 'T', 'A'});
        b.putInt(112, 128);
        b.put(128, new byte[]{'A', 'C', 'I', '0'});
        b.putLong(144, Long.parseUnsignedLong(title, 16));
        return b.array();
    }
}
