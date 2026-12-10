package dev.nxnative.android;

import android.app.*;
import android.content.*;
import android.net.Uri;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.concurrent.*;

/** Local/manual SAF exchange. The running host only consumes pending keys on its next start. */
final class PipelineCaches {
    static final int IMPORT=2261, EXPORT=2262;
    private static Game pending;
    private static final ExecutorService IO=Executors.newSingleThreadExecutor();
    static final String[] MODES={"Native background (0.3.1)", "Off"};
    static int mode(Context a,String id){
        var p=a.getSharedPreferences("pipeline-preload",0);
        int fallback=p.contains(id) && p.getInt(id,2)==2?1:0; // explicit old Off is preserved; Full/Quick become native background
        int n=p.getInt(id+".native257",fallback);return n>=0 && n<2?n:0;
    }
    static File local(Context a,String id){return new File(a.getExternalFilesDir(null),"temp/"+id+"/vk_pipelines.keys");}
    static File community(Context a,Game g) throws IOException {
        byte[] digest=PipelineCatalog.digest(PipelineCatalog.exportFile(identity(g),PipelineCatalog.empty()));
        StringBuilder hex=new StringBuilder();for(byte b:digest)hex.append(String.format(java.util.Locale.ROOT,"%02x",b&255));
        return new File(local(a,g.titleId).getPath()+".community-"+hex);
    }
    static PipelineCatalog.Identity identity(Game g) throws IOException {
        Pack p=Pack.read(new File(g.packDir)); Profile prof=Profile.of(g.titleId);
        if(prof==null || !p.titleId.equals(g.titleId)) throw new IOException("Pack/profile mismatch");
        ArrayList<String> builds=new ArrayList<>(p.builds); Collections.sort(builds);
        if(builds.isEmpty()) throw new IOException("Pack has no module Build IDs");
        return new PipelineCatalog.Identity(g.titleId,p.version,String.join(";",builds),prof.shaderInputs,
            dev.nxnative.android.Chains.CHAIN(),dev.nxnative.android.Chains.VK(),dev.nxnative.android.Chains.ABI());
    }
    static void pick(MainActivity a,Game g,boolean export){
        pending=g;
        Intent i=new Intent(export?Intent.ACTION_CREATE_DOCUMENT:Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/octet-stream");
        if(export)i.putExtra(Intent.EXTRA_TITLE,g.titleId+"-Evolved-Pipelines.epc");
        a.startActivityForResult(i,export?EXPORT:IMPORT);
    }
    /** 342: deletes the game's driver pipeline caches (vk_pipelines*.bin) and prewarm key lists (vk_pipelines.keys and its community files). A prewarm
     *  key whose shader the driver's compiler cannot take (Pokémon Sword on a Mali-G720) crashed every start until they were removed; the next start
     *  builds them again. The pack's shader library is kept. */
    static void clear(Activity a,Game g){
        new AlertDialog.Builder(a).setTitle(Words.s("clear_shader_cache","Clear shader cache"))
            .setMessage(Words.s("clear_shader_cache_msg","Delete this game's pipeline cache and prewarm list? The next start compiles its shaders again (slower first loading)."))
            .setNegativeButton(android.R.string.cancel,null)
            .setPositiveButton(android.R.string.ok,(d,w)->IO.execute(()->{
                String msg;
                if(running(a)) msg=Words.s("clear_shader_cache_running","Stop the running game first");
                else{
                    int n=0; File dir=local(a,g.titleId).getParentFile(); File[] fs=dir==null?null:dir.listFiles();
                    if(fs!=null)for(File f:fs)if(f.isFile() && f.getName().startsWith("vk_pipelines") && f.delete())n++;
                    msg=Words.s("clear_shader_cache_done","Shader cache cleared")+" ("+n+")";
                }
                String t=msg;a.runOnUiThread(()->Toast.makeText(a,t,Toast.LENGTH_LONG).show());
            })).show();
    }
    static boolean running(Context a){
        ActivityManager am=(ActivityManager)a.getSystemService(Context.ACTIVITY_SERVICE);
        List<ActivityManager.RunningAppProcessInfo> ps=am.getRunningAppProcesses();
        if(ps!=null)for(ActivityManager.RunningAppProcessInfo p:ps)if(p.processName.equals(a.getPackageName()+":game"))return true;
        return false;
    }
    static boolean result(MainActivity a,int request,int result,Intent data){
        if(request!=IMPORT && request!=EXPORT)return false;
        if(result!=Activity.RESULT_OK || data==null || data.getData()==null)return true;
        Game g=pending; Uri uri=data.getData();
        if(g==null){Toast.makeText(a,Tx.s(R.string.ui_open_this_game_s_pipeline_settings),Toast.LENGTH_LONG).show();return true;}
        IO.execute(()->{
            String msg;
            try {
                PipelineCatalog.Identity id=identity(g);
                byte[] local=PipelineCatalog.file(local(a,g.titleId)), old=PipelineCatalog.file(community(a,g));
                if(request==EXPORT){
                    byte[] raw=PipelineCatalog.merge(local,old), env=PipelineCatalog.exportFile(id,raw);
                    try(OutputStream out=a.getContentResolver().openOutputStream(uri,"wt")){if(out==null)throw new IOException("Cannot write document");out.write(env);}
                    msg="Exported "+PipelineCatalog.records(raw).size()+" pipeline keys";
                }else{
                    if(running(a))throw new IOException("Stop the running game before importing its catalog");
                    byte[] raw;try(InputStream in=a.getContentResolver().openInputStream(uri)){raw=PipelineCatalog.importFile(id,PipelineCatalog.read(in));}
                    byte[] before=PipelineCatalog.merge(local,old), all=PipelineCatalog.merge(before,raw);
                    int added=PipelineCatalog.records(all).size()-PipelineCatalog.records(before).size();
                    // Pending only: imports never replace the device's own catalog or driver cache.
                    PipelineCatalog.atomic(community(a,g),PipelineCatalog.merge(old,raw));
                    msg="Imported "+added+" new keys; considered at next Play (local keys first)";
                }
            }catch(Exception e){msg="Pipeline catalog: "+e.getMessage();}
            String text=msg;a.runOnUiThread(()->Toast.makeText(a,text,Toast.LENGTH_LONG).show());
        });return true;
    }
}
