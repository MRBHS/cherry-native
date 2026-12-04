package dev.nxnative.android;
import java.io.*;
import java.nio.*;
import java.nio.file.*;
import java.util.*;
public final class PipelineCatalogTest {
    static int checks;
    interface Action { void run() throws Exception; }
    static void check(boolean ok){if(!ok)throw new AssertionError();checks++;}
    static void reject(Action a)throws Exception{try{a.run();throw new AssertionError("accepted invalid catalog");}catch(IOException expected){checks++;}}
    static byte[] raw(long... keys)throws Exception{
        byte[] bytes=new byte[24+keys.length*48];System.arraycopy(PipelineCatalog.empty(),0,bytes,0,24);
        ByteBuffer b=ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);b.putInt(12,keys.length);
        for(int i=0;i<keys.length;i++){b.put(24+i*48,(byte)1);b.putLong(32+i*48,keys[i]);}return bytes;
    }
    public static void main(String[] args)throws Exception{
        var id=new PipelineCatalog.Identity("0400486024DEC000","131072","main=synthetic","inputs","chain","vk","abi");
        byte[] a=raw(1,2),b=raw(2,3),merged=PipelineCatalog.merge(a,b);
        check(PipelineCatalog.records(merged).size()==3);
        check(Arrays.equals(merged,PipelineCatalog.merge(merged,merged)));
        byte[] env=PipelineCatalog.exportFile(id,merged);
        check(Arrays.equals(merged,PipelineCatalog.importFile(id,env)));
        reject(()->PipelineCatalog.importFile(new PipelineCatalog.Identity("different"),env));
        byte[] corrupt=env.clone();corrupt[corrupt.length-1]^=1;reject(()->PipelineCatalog.importFile(id,corrupt));
        for(int cut=0;cut<merged.length;cut++){byte[] trunc=Arrays.copyOf(merged,cut);reject(()->PipelineCatalog.records(trunc));}
        byte[] extra=Arrays.copyOf(merged,merged.length+1);reject(()->PipelineCatalog.records(extra));
        for(int offset:new int[]{0,8,12,16,20,24,25,26,28}){
            byte[] bad=merged.clone();bad[offset]=(byte)255;reject(()->PipelineCatalog.records(bad));
        }
        byte[] invalidDuplicate=raw(1,1);invalidDuplicate[24+48]=(byte)127;reject(()->PipelineCatalog.merge(a,invalidDuplicate));
        byte[] gfx=new byte[24+48+216];System.arraycopy(PipelineCatalog.empty(),0,gfx,0,24);
        ByteBuffer g=ByteBuffer.wrap(gfx).order(ByteOrder.LITTLE_ENDIAN);g.putInt(12,1);g.putInt(28,212);g.putLong(32,1);g.putInt(72,37);
        gfx[72+40]=1;gfx[72+41]=1;gfx[72+42]=3;gfx[72+144+7]=15;
        check(PipelineCatalog.records(gfx).size()==1);
        for(int off:new int[]{40,41,42,43,44,45,46,47,48,49,50,51,144,145,146,147,148,149,150,151,208}){
            byte[] bad=gfx.clone();bad[72+off]=(byte)255;reject(()->PipelineCatalog.records(bad));
        }
        byte[] fmt=gfx.clone();ByteBuffer.wrap(fmt).order(ByteOrder.LITTLE_ENDIAN).putInt(72,1000156000);reject(()->PipelineCatalog.records(fmt));
        Path dir=Files.createTempDirectory("evo222-");File f=dir.resolve("keys").toFile();
        PipelineCatalog.atomic(f,a);check(Arrays.equals(a,PipelineCatalog.file(f)));
        PipelineCatalog.atomic(f,PipelineCatalog.merge(PipelineCatalog.file(f),b));check(Arrays.equals(merged,PipelineCatalog.file(f)));
        PipelineCatalog.atomic(f,PipelineCatalog.empty());check(Arrays.equals(merged,PipelineCatalog.file(f)));
        Files.write(dir.resolve("interrupted.tmp"),new byte[]{1,2});check(Arrays.equals(merged,PipelineCatalog.file(f)));
        reject(()->PipelineCatalog.atomic(f,fmt));check(Arrays.equals(merged,PipelineCatalog.file(f)));
        File blocked=dir.resolve("directory").toFile();blocked.mkdir();Files.write(blocked.toPath().resolve("keep"),a);
        reject(()->PipelineCatalog.atomic(blocked,b));check(Files.exists(blocked.toPath().resolve("keep")));
        long[] many=new long[PipelineCatalog.MAX_RECORDS];for(int i=0;i<many.length;i++)many[i]=i+1;
        byte[] full=raw(many),capped=PipelineCatalog.merge(full,raw(999999));check(Arrays.equals(full,capped));
        for(Path p:Files.walk(dir).sorted(Comparator.reverseOrder()).toList())Files.delete(p);
        System.out.println("PipelineCatalog: "+checks+" checks passed");
    }
}
