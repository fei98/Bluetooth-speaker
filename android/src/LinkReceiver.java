package studio.pixelshop.clock;

import android.Manifest;
import android.bluetooth.*;
import android.content.*;
import android.os.*;
import java.io.*;
import java.util.Locale;
import java.util.UUID;
import java.util.concurrent.atomic.AtomicBoolean;

public final class LinkReceiver extends BroadcastReceiver {
    private static final AtomicBoolean busy=new AtomicBoolean();
    private static final UUID PORT=UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");
    static SharedPreferences prefs(Context c){return c.getSharedPreferences("clock",0);}
    static boolean allowed(Context c){
        return Build.VERSION.SDK_INT<31 || c.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)==0;
    }
    static String packet(long epoch){
        return String.format(Locale.US,"PB1 U%013d\n",epoch);
    }
    static String send(Context c,BluetoothDevice device,boolean automatic){
        if(!busy.compareAndSet(false,true))return "正在校时，请稍候";
        try{
            if(!allowed(c) || device==null || device.getBondState()!=BluetoothDevice.BOND_BONDED)
                return "请先配对音箱并允许蓝牙连接";
            if(automatic)SystemClock.sleep(950);
            for(int tries=0;tries<2;tries++){
                if(automatic && (!prefs(c).getBoolean("auto",false) ||
                    !device.getAddress().equals(prefs(c).getString("target",""))))return "未启用自动校时";
                try(BluetoothSocket socket=device.createRfcommSocketToServiceRecord(PORT)){
                    Handler h=new Handler(Looper.getMainLooper());
                    Runnable timeout=()->{try{socket.close();}catch(IOException ignored){}};
                    h.postDelayed(timeout,3100);
                    try{
                        socket.connect();
                        OutputStream out=socket.getOutputStream();
                        long now=System.currentTimeMillis();
                        String command=tries==0?packet(now):String.format(Locale.US,"PB1 T%08d\n",(now+28800000L)%86400000L);
                        out.write(command.getBytes("US-ASCII"));
                        out.flush();
                        InputStream in=socket.getInputStream();
                        for(byte b:"PB1 OK\n".getBytes("US-ASCII"))
                            if(in.read()!=b)throw new IOException("Invalid response");
                        prefs(c).edit().putLong("last",System.currentTimeMillis())
                            .putBoolean("wasAuto",automatic).commit();
                        return tries==0?"已同步日期和北京时间":"已同步时间，请核对日期";
                    }finally{h.removeCallbacks(timeout);}
                }catch(IOException ex){
                    if(tries==0)SystemClock.sleep(350);
                }
            }
            return "未收到音箱确认，请检查连接后重试";
        }catch(SecurityException ex){return "请允许附近设备权限";}
        finally{busy.set(false);}
    }
    @Override public void onReceive(Context c,Intent intent){
        if(!BluetoothDevice.ACTION_ACL_CONNECTED.equals(intent.getAction()) ||
           !allowed(c)||!prefs(c).getBoolean("auto",false))return;
        BluetoothDevice d=intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
        if(d==null || !d.getAddress().equals(prefs(c).getString("target","")))return;
        PendingResult active=goAsync();
        Context app=c.getApplicationContext();
        new Thread(()->{
            try{
                String result=send(app,d,true);
                prefs(app).edit().putString("result",result).commit();
            }finally{active.finish();}
        },"clock-link").start();
    }
}
