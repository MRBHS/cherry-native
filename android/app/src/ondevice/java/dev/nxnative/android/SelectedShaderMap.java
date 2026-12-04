package dev.nxnative.android;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/** Compares the identity of selected records without relying on their package offsets. */
final class SelectedShaderMap {
    private static Map<String, String> stages(File file) throws IOException {
        Map<String, String> stages = new HashMap<>();
        for (String row : Files.readAllLines(file.toPath())) {
            if (row.isEmpty() || row.startsWith("#") || row.startsWith("package\t")) continue;
            String[] fields = row.split("\t", 5);
            if (fields.length < 4) throw new IOException("Invalid shader map row");
            String previous = stages.putIfAbsent(fields[3], fields[2]);
            if (previous != null && !previous.equals(fields[2])) {
                throw new IOException("Conflicting stages for shader " + fields[3]);
            }
        }
        return stages;
    }

    static boolean matches(File expected, File actual, List<String> selected) throws IOException {
        if (selected == null || selected.isEmpty()) return false;
        Map<String, String> want = stages(expected), have = stages(actual);
        java.util.Set<String> required = new java.util.HashSet<>(selected);
        for (String name : List.of("shader_pairs.tsv", "pso_pairs.tsv")) {
            File pairs = new File(expected.getParentFile(), name);
            if (!pairs.isFile()) continue;
            for (String row : Files.readAllLines(pairs.toPath())) {
                if (row.isBlank() || row.stripLeading().startsWith("#")) continue;
                String[] fields = row.trim().split("\\s+");
                if (fields.length == 2 && selected.contains(fields[0]) && want.containsKey(fields[1])) {
                    required.add(fields[1]);
                }
            }
        }
        for (String key : required) {
            String stage = want.get(key);
            if (stage == null || !stage.equals(have.get(key))) return false;
        }
        return true;
    }
}
