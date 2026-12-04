package dev.nxnative.android;
import android.content.SharedPreferences;
import java.lang.reflect.Proxy;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.Map;
import org.json.JSONObject;

/** Exercises the real migration and durable job transition without Android storage or a GPU. */
public final class Evolved270Test {
    static void check(boolean result) { if (!result) throw new AssertionError(); }
    static SharedPreferences prefs(Map<String,Object> data) {
        var loader = Evolved270Test.class.getClassLoader();
        var editor = Proxy.newProxyInstance(loader, new Class[]{SharedPreferences.Editor.class}, (self,m,a) -> {
            if (m.getName().equals("commit")) return true;
            data.put((String)a[0],a[1]); return self;
        });
        return (SharedPreferences)Proxy.newProxyInstance(loader, new Class[]{SharedPreferences.class}, (self,m,a) -> switch(m.getName()) {
            case "getAll" -> Map.copyOf(data);
            case "getBoolean" -> data.getOrDefault(a[0],a[1]);
            case "edit" -> editor;
            default -> throw new AssertionError(m);
        });
    }
    public static void main(String[] args) throws Exception {
        String id = "0400486024DEC000", suffix = "@"+id;
        int[] expected = {3,2,1,4,3};
        for (int mode=0; mode<5; mode++) {
            var data = new HashMap<String,Object>();
            data.put("evo218.ndsr"+suffix,mode); data.put("evo261.scene"+suffix,"540p");
            data.put("fps260.cap"+suffix,45); var settings=prefs(data);
            EvolvedMigration.apply(settings);
            check(data.get("ndsr_choice2"+suffix).equals(expected[mode]));
            check(data.containsKey("native_nearest"+suffix)==(mode==4));
            check(data.get("res_preset"+suffix).equals("fixed540"));
            check(data.get("fps_cap"+suffix).equals(30));
            data.remove("res_preset"+suffix); EvolvedMigration.apply(settings);
            check(!data.containsKey("res_preset"+suffix));
        }
        var empty = new HashMap<String,Object>();
        EvolvedMigration.apply(prefs(empty)); check(empty.size()==1);
        var legacy = new HashMap<String,Object>();
        legacy.put("fps260.cap", 60);
        legacy.put("fps260.hold60"+suffix, true);
        legacy.put("evo218.DM_VK_MESH_REPLAY"+suffix, false);
        legacy.put("evo261.resolution_policy"+suffix, "legacy260");
        legacy.put("evo261.scene"+suffix, "720p");
        EvolvedMigration.apply(prefs(legacy));
        check(legacy.get("window"+suffix).equals("1280x720") && legacy.get("scene_res"+suffix).equals(""));
        check(legacy.get("fps_cap"+suffix).equals(60) && legacy.get("hold60"+suffix).equals(true));
        check(legacy.get("mesh_replay_policy"+suffix).equals(1));
        Path root=Path.of(args[0]), prior=Files.createDirectories(root.resolve("pack"));
        Files.writeString(prior.resolve("pack.tsv"),"previous");
        var steps=new JSONObject();
        for(String step:Job.STEPS) steps.put(step,new JSONObject().put("state","done"));
        var data=new JSONObject().put("format",Job.FORMAT).put("pack",prior.toString())
            .put("title_id",id).put("steps",steps).put("apk",Job.apk());
        var file=root.resolve("ondevice/job.json").toFile();
        Job job=Job.of(file,data.toString()); job.isolateRepair();
        check(!job.pack().equals(prior.toFile()));
        check(job.stepState("rewrite").equals("pending"));
        check(job.stepState("pack").equals("pending"));
        Job retry=Job.read(file); retry.isolateRepair(); check(retry.pack().equals(job.pack()));
        check(Files.readString(prior.resolve("pack.tsv")).equals("previous"));
        System.out.println("Five upscaler choices, scene/cap migration, reset, first install, and interrupted repair passed");
    }
}
