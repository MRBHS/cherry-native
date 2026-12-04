package dev.nxnative.android;

import java.io.*;
import java.nio.*;
import java.nio.file.*;
import java.security.MessageDigest;
import java.util.*;

/** Versioned keys only, never driver cache bytes or shader modules. No Android dependency. */
final class PipelineCatalog {
    static final int MAX_BYTES = 32 << 20, MAX_RECORDS = 16384;
    static final int GKEY = 992, LAYOUT = 923826477, HEADER = 24;
    static final byte[] MAGIC = new byte[]{'N','X','V','K','P','W','2',0};
    static final long ENVELOPE = 0x45564f5043415431L; // EVOPCAT1
    static final class Identity {
        final String[] fields;
        Identity(String... fields) { this.fields = fields.clone(); }
    }
    static byte[] read(InputStream in) throws IOException {
        if (in == null) throw new IOException("Cannot open document");
        ByteArrayOutputStream out = new ByteArrayOutputStream(); byte[] buf = new byte[16384]; int n;
        while ((n = in.read(buf)) != -1) {
            if (n > MAX_BYTES - out.size()) throw new IOException("Catalog exceeds 32 MiB");
            out.write(buf, 0, n);
        }
        return out.toByteArray();
    }
    static byte[] file(File f) throws IOException {
        if (!f.isFile()) return empty();
        if (f.length() > MAX_BYTES) throw new IOException("Catalog exceeds 32 MiB");
        try (InputStream in = new FileInputStream(f)) { return read(in); }
    }
    static byte[] empty() {
        ByteBuffer b = ByteBuffer.allocate(HEADER).order(ByteOrder.LITTLE_ENDIAN);
        b.put(MAGIC).putInt(GKEY).putInt(0).putInt(LAYOUT).putInt(0); return b.array();
    }
    static int u(byte[] b, int i) { return b[i] & 255; }
    static boolean fmt(int f, boolean depth) { return f == 0 || (depth ? f >= 124 && f <= 130 : f >= 1 && f <= 123); }
    static void validRecord(byte[] data, int o, int len, ByteBuffer b) throws IOException {
        int kind = u(data,o), n = b.getInt(o+4), k = o+48;
        if (kind > 2 || u(data,o+1) != 0 || u(data,o+2) > 64 || u(data,o+3) > 64 || b.getLong(o+8)==0)
            throw new IOException("Invalid pipeline kind, flags or shader key");
        if (kind == 1) {
            if (n != 0 || u(data,o+2)!=0 || u(data,o+3)!=0) throw new IOException("Invalid compute record");
            for (int i=1;i<5;i++) if(b.getLong(o+8+i*8)!=0) throw new IOException("Invalid compute stages");
            return;
        }
        if ((n!=212 && n!=GKEY) || (kind==2 && (b.getLong(o+16)==0 || b.getLong(o+32)!=0 || b.getLong(o+40)!=0 || u(data,o+2)!=0 || u(data,o+3)!=0)))
            throw new IOException("Invalid graphics record length or mesh stages");
        int colors=u(data,k+40), samples=u(data,k+41);
        if(colors>8 || (samples!=1 && samples!=2 && samples!=4 && samples!=8) || u(data,k+42)>10 || u(data,k+43)>2 || u(data,k+47)>15 || u(data,k+49)>4 || u(data,k+50)>8)
            throw new IOException("Invalid pipeline state");
        for(int i: new int[]{44,45,46,48,51}) if(u(data,k+i)>1) throw new IOException("Invalid boolean state");
        for(int i=0;i<8;i++) {
            if(!fmt(b.getInt(k+i*4),false)) throw new IOException("Unsupported color format");
            int a=k+144+i*8;
            if(u(data,a)>1 || u(data,a+1)>18 || u(data,a+2)>18 || u(data,a+3)>4 || u(data,a+4)>18 || u(data,a+5)>18 || u(data,a+6)>4 || u(data,a+7)>15)
                throw new IOException("Invalid blend state");
        }
        if(!fmt(b.getInt(k+32),true) || !fmt(b.getInt(k+36),true)) throw new IOException("Invalid depth format");
        int stat=b.getInt(k+208);
        if(stat<0 || stat>1 || n!=(stat==1?GKEY:212)) throw new IOException("Invalid vertex input size");
        if(stat==1) {
            for(int i=0;i<32;i++) { int a=k+212+i*12;
                if(u(data,a+9)>1 || (u(data,a+9)==1 && (!fmt(b.getInt(a),false) || b.getInt(a)==0 || u(data,a+8)>32))) throw new IOException("Invalid vertex attribute"); }
            for(int i=0;i<33;i++) if(u(data,k+596+i*12+8)>1) throw new IOException("Invalid vertex binding");
        }
    }
    static List<byte[]> records(byte[] data) throws IOException {
        if(data.length<HEADER || data.length>MAX_BYTES) throw new IOException("Invalid catalog size");
        ByteBuffer b=ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN);
        if(!Arrays.equals(Arrays.copyOf(data,8),MAGIC) || b.getInt(8)!=GKEY || b.getInt(16)!=LAYOUT || b.getInt(20)!=0) throw new IOException("Incompatible catalog layout");
        int count=b.getInt(12), o=HEADER;
        if(count<0 || count>MAX_RECORDS) throw new IOException("Invalid record count");
        List<byte[]> out=new ArrayList<>();
        for(int i=0;i<count;i++) {
            if(data.length-o<48) throw new IOException("Truncated record");
            int n=b.getInt(o+4);
            if(n<0 || n>GKEY) throw new IOException("Invalid key length");
            int len=48+((n+7)&~7);
            if(len>data.length-o) throw new IOException("Truncated key");
            validRecord(data,o,len,b); // duplicates are validated too
            out.add(Arrays.copyOfRange(data,o,o+len)); o+=len;
        }
        if(o!=data.length) throw new IOException("Unexpected trailing bytes");
        return out;
    }
    static final class Bytes {
        final byte[] value; Bytes(byte[] b){value=b;}
        public int hashCode(){return Arrays.hashCode(value);}
        public boolean equals(Object b){return b instanceof Bytes && Arrays.equals(value,((Bytes)b).value);}
    }
    static byte[] merge(byte[] local, byte[] extra) throws IOException {
        LinkedHashMap<Bytes,byte[]> set=new LinkedHashMap<>();
        for(byte[] r:records(local)) set.put(new Bytes(r),r);
        for(byte[] r:records(extra)) { Bytes key=new Bytes(r); if(!set.containsKey(key) && set.size()<MAX_RECORDS) set.put(key,r); }
        ByteArrayOutputStream out=new ByteArrayOutputStream(); byte[] h=empty();
        ByteBuffer.wrap(h).order(ByteOrder.LITTLE_ENDIAN).putInt(12,set.size()); out.write(h);
        for(byte[] r:set.values()) out.write(r);
        if(out.size()>MAX_BYTES) throw new IOException("Merged catalog exceeds limit"); return out.toByteArray();
    }
    static byte[] digest(byte[] b) throws IOException {
        try{return MessageDigest.getInstance("SHA-256").digest(b);}catch(Exception e){throw new IOException(e);}
    }
    static byte[] exportFile(Identity id, byte[] raw) throws IOException {
        int count=records(raw).size(); ByteArrayOutputStream out=new ByteArrayOutputStream(); DataOutputStream d=new DataOutputStream(out);
        d.writeLong(ENVELOPE); d.writeInt(1); d.writeInt(id.fields.length);
        for(String f:id.fields) { if(f.length()>2048) throw new IOException("Metadata too long"); d.writeUTF(f); }
        d.writeInt(count); d.writeInt(raw.length); d.write(raw); d.flush();
        byte[] content=out.toByteArray(); out.write(digest(content)); return out.toByteArray();
    }
    static byte[] importFile(Identity id, byte[] envelope) throws IOException {
        if(envelope.length<64 || envelope.length>MAX_BYTES) throw new IOException("Invalid envelope size");
        int end=envelope.length-32; byte[] content=Arrays.copyOf(envelope,end);
        if(!MessageDigest.isEqual(digest(content),Arrays.copyOfRange(envelope,end,envelope.length))) throw new IOException("Catalog checksum mismatch");
        DataInputStream d=new DataInputStream(new ByteArrayInputStream(content));
        if(d.readLong()!=ENVELOPE || d.readInt()!=1 || d.readInt()!=id.fields.length) throw new IOException("Unknown catalog version");
        for(String f:id.fields) if(!f.equals(d.readUTF())) throw new IOException("Different game build, profile, shader chain or ABI");
        int count=d.readInt(), n=d.readInt();
        if(n<HEADER || n>MAX_BYTES || n!=d.available()) throw new IOException("Invalid catalog payload size");
        byte[] raw=new byte[n]; d.readFully(raw);
        if(records(raw).size()!=count) throw new IOException("Count mismatch"); return raw;
    }
    static void atomic(File dest, byte[] data) throws IOException {
        records(data); if(data.length==HEADER) return; // never replace a catalog with an empty snapshot
        Files.createDirectories(dest.getParentFile().toPath());
        File tmp=File.createTempFile("pipeline-", ".tmp",dest.getParentFile());
        try {
            try(FileOutputStream out=new FileOutputStream(tmp)) {out.write(data);out.getFD().sync();}
            Files.move(tmp.toPath(),dest.toPath(),StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
        } finally { Files.deleteIfExists(tmp.toPath()); }
    }
}
