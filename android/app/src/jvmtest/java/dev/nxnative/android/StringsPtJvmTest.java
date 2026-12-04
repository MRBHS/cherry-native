package dev.nxnative.android;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.Set;
import java.util.TreeSet;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * DEF-B B7: every string, plural and string array of values/ has its Portuguese in values-pt-rBR/ (translatable="false" ones excepted). Args: the res folder.
 * Gradle's check and preBuild (stringsPtTest) and dm/tools/tests/test_android_prefssplit.py run it. Exit 0 and "ok N", or the missing keys and exit 1.
 */
public final class StringsPtJvmTest {
    private static final Pattern NAME = Pattern.compile("<(string|plurals|string-array)\\s+name=\"([^\"]+)\"([^>]*)>");

    static Set<String> names(Path dir) throws Exception {
        Set<String> out = new TreeSet<>();
        try (java.util.stream.Stream<Path> fs = Files.list(dir)) {
            for (Path xml : (Iterable<Path>) fs.filter(p -> p.toString().endsWith(".xml"))::iterator) {
                Matcher m = NAME.matcher(new String(Files.readAllBytes(xml), StandardCharsets.UTF_8));
                while (m.find()) if (!m.group(3).contains("translatable=\"false\"")) out.add(m.group(2));
            }
        }
        return out;
    }

    public static void main(String[] a) throws Exception {
        Path res = Paths.get(a[0]);
        Set<String> en = names(res.resolve("values")), pt = names(res.resolve("values-pt-rBR"));
        Set<String> miss = new TreeSet<>(en);
        miss.removeAll(pt);
        if (!miss.isEmpty()) { System.err.println("FAIL " + miss.size() + " key(s) of values/ missing in values-pt-rBR/: " + miss); System.exit(1); }
        System.out.println("ok " + en.size());
    }
}
