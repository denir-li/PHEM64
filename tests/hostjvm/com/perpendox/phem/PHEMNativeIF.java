// Test program that takes the place of the app's PHEMNativeIF and runs libpose.so in a desktop
// Java VM. Arguments: working directory, path of the library, device.
// 測試程式：取代 App 的 PHEMNativeIF，在桌面版 Java VM 中執行 libpose.so。參數依序為工作目錄、函
// 式庫路徑、機種。
package com.perpendox.phem;
import java.nio.*; import java.nio.file.*; import java.util.*;
public class PHEMNativeIF {
  static native void SetPHEMDir(String d); static native Object GetSessionInfo(); static native Object GetROMDevices(String r);
  static native Object GetDeviceMemories(String d); static native void NewSession(String r,String m,String d,String s);
  static native void RestartSession(String p); static native void SaveSession(String p); static native String GetCurrentDevice();
  static native int HandleIdle(ByteBuffer b); static native boolean PenDown(int x,int y); static native boolean PenUp(int x,int y);
  static native boolean ButtonEvent(int b,boolean d); static native void ResetEmulator(int t);
  static native void PauseEmulation(); static native void ResumeEmulation(); static native void ShutdownEmulator(String s);
  static native String GetCurrentCardDir(); static native void SetCurrentCardDir(String d); static native boolean GetCardMountStatus(); static native void SetCardMountStatus(boolean m);
  static volatile ByteBuffer buf=ByteBuffer.allocateDirect(332*452*2); static volatile int W=332,H=452,dialogs=0,updates=0;
  static void Native_Crash_cb(){System.out.println("NATIVE CRASH");}
  static void Resize_Window_cb(int w,int h){System.out.println("  window "+w+"x"+h+" on "+Thread.currentThread().getName());W=w;H=h;buf=ByteBuffer.allocateDirect(w*h*2);}
  static int dlg(String k,Integer[] ids,String[] l,Boolean[] p){if(++dialogs>4){System.out.println("too many dialogs");System.out.flush();Runtime.getRuntime().halt(99);}System.out.println("  "+k+" dialog: "+Arrays.toString(l)+Arrays.toString(ids));return ids.length>1?ids[1]:0;}
  static int Common_Dialog_cb(Integer[] i,String[] l,Boolean[] p){return dlg("common",i,l,p);}
  static int Reset_Dialog_cb(Integer[] i,String[] l,Boolean[] p){return dlg("reset",i,l,p);}
  static void Start_Vibration_cb(){} static void Stop_Vibration_cb(){} static void Set_LED_cb(int a,int b,int c){} static void Clear_LED_cb(){}
  static void Queue_Sound_cb(int f,int d,int a){} static void Set_Clip_cb(byte[] b){} static ByteBuffer Get_Clip_cb(){return ByteBuffer.allocateDirect(1);}
  static void idle(int ms)throws Exception{long e=System.currentTimeMillis()+ms;while(System.currentTimeMillis()<e){if(HandleIdle(buf)!=0)updates++;Thread.sleep(20);}}
  static void check(boolean ok,String m){System.out.println((ok?"PASS ":"FAIL ")+m);if(!ok)fails++;} static int fails=0;
  static int tick(Path d)throws Exception{for(int i=0;i<50;i++){byte[] b=Files.exists(d.resolve("tick"))?Files.readAllBytes(d.resolve("tick")):new byte[0];if(b.length==4)return ByteBuffer.wrap(b).getInt();idle(20);}return -1;}
  public static void main(String[] a)throws Exception{
    Path d=Paths.get(a[0]); System.load(a[1]); SetPHEMDir(d.toString()); String dev=a[2];
    Object[] devs=(Object[])GetROMDevices(d+"/test.rom"); check(devs!=null&&devs.length>0,"GetROMDevices -> "+(devs==null?0:devs.length)+" devices");
    Object[] mem=(Object[])GetDeviceMemories(dev); check(mem!=null&&mem.length>0,"GetDeviceMemories -> "+Arrays.toString(mem));
    NewSession(d+"/test.rom","2048",dev,""); idle(1500);
    check(dev.equals(GetCurrentDevice()),"session running, device "+GetCurrentDevice()); check(updates>0,"screen updates delivered: "+updates);
    check(!GetCardMountStatus(),"card status readable while paused on syscall"); SetCurrentCardDir(d+"/card");
    check((d+"/card/").equals(GetCurrentCardDir()),"card dir = "+GetCurrentCardDir()); SetCardMountStatus(true); check(GetCardMountStatus(),"card mounted");
    Files.write(d.resolve("trigger"),new byte[]{1}); idle(2500);
    byte[] o=Files.exists(d.resolve("out.txt"))?Files.readAllBytes(d.resolve("out.txt")):new byte[0];
    int n=o.length-8; String t=n>0?new String(o,0,n,"UTF-8"):""; Set<String> L=new TreeSet<>(Arrays.asList(t.split("\n")));
    System.out.println("  guest saw: "+L); check(t.startsWith(d+"/card"),"HostSlotRoot returned the card path to guest code");
    check(L.contains("PALM")&&L.contains("hello.txt")&&L.contains("two.prc"),"guest HostReadDir lists the card directory");
    if(n>0){ByteBuffer b=ByteBuffer.wrap(o,n,8);int sz=b.getInt(),fr=b.getInt();check(sz>0&&fr>0&&fr<=sz,"volume size/free = "+sz+" / "+fr);}
    for(int i=0;i<20;i++){PauseEmulation();ResumeEmulation();PenDown(50,50);PenUp(50,50);ButtonEvent(0,true);ButtonEvent(0,false);idle(20);} check(true,"20x pause/resume + input");
    int t1=tick(d); check(t1>0,"CPU loop counter "+t1); SaveSession(d+"/a.psf"); check(Files.size(d.resolve("a.psf"))>1000,"session saved, "+Files.size(d.resolve("a.psf"))+" bytes");
    ShutdownEmulator(d+"/b.psf"); check(true,"shutdown"); check(Files.exists(d.resolve("b.psf")),"autosave written");
    Files.deleteIfExists(d.resolve("tick")); RestartSession(d+"/a.psf"); idle(1500); int t2=tick(d); check(t2>=t1,"restored session continues: "+t1+" -> "+t2);
    ShutdownEmulator(d+"/c.psf"); for(int i=0;i<5;i++){RestartSession(d+"/a.psf");idle(300);ShutdownEmulator(d+"/c.psf");} check(true,"5x restart/shutdown");
    check(dialogs==0,"no error dialogs ("+dialogs+")"); System.out.println(fails==0?"ALL PASS":"FAILS "+fails); System.out.flush(); Runtime.getRuntime().halt(fails);
  }
}
