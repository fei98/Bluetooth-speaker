package studio.pixelshop.clock;

import android.Manifest;
import android.app.Activity;
import android.bluetooth.*;
import android.content.*;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.*;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.text.SimpleDateFormat;

public final class MainActivity extends Activity {
    private static final int INK=0xfff2f4ff, MUTED=0xffb9c4e0, MINT=0xff85efd8, BG=0xff10152c;
    private final List<BluetoothDevice> choices=new ArrayList<>();
    private Spinner devices;
    private Button sync;
    private Switch auto;
    private TextView result,stamp;
    private LinearLayout stack;
    private boolean sending=false;
    private SharedPreferences prefs;
    private final SharedPreferences.OnSharedPreferenceChangeListener updates=(p,k)->{
        if("last".equals(k)||"wasAuto".equals(k))showStamp();
        if("result".equals(k)&&!sending)result.setText(p.getString(k,""));
    };

    private int dp(int n){return (int)(getResources().getDisplayMetrics().density*n+.5f);}
    private void add(View v,int top){
        LinearLayout.LayoutParams l=new LinearLayout.LayoutParams(-1,-2);
        l.topMargin=dp(top);
        stack.addView(v,l);
    }
    private TextView text(String s,int size,int color,int gap){
        TextView v=new TextView(this);
        v.setText(s); v.setTextSize(size); v.setTextColor(color);
        v.setLineSpacing(dp(3),1);
        add(v,gap);
        return v;
    }
    private void showStamp(){
        long ms=prefs.getLong("last",0);
        SimpleDateFormat fmt=new SimpleDateFormat("MM-dd  HH:mm:ss",Locale.CHINA);
        fmt.setTimeZone(TimeZone.getTimeZone("GMT+08:00"));
        stamp.setText(ms==0?"尚未收到校时确认":("上次"+(prefs.getBoolean("wasAuto",false)?"自动":"手动")+"校时    "+fmt.format(new Date(ms))));
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        prefs=LinkReceiver.prefs(this);
        getWindow().setStatusBarColor(BG);getWindow().setNavigationBarColor(BG);
        ScrollView page=new ScrollView(this);
        page.setBackgroundColor(BG);
        page.setFitsSystemWindows(true);
        stack=new LinearLayout(this);stack.setOrientation(LinearLayout.VERTICAL);
        stack.setPadding(dp(24),dp(34),dp(24),dp(30));
        page.addView(stack);setContentView(page);
        text("PIXEL  BAKERY     /     UTC+8",13,MINT,0).setLetterSpacing(.1f);
        text("小店校时",32,INK,10).setTypeface(Typeface.DEFAULT_BOLD);
        text("首次使用请先在系统蓝牙中配对 Pixel Bakery，再选择音箱并点一次同步。",15,MUTED,10);
        text("已配对的音箱",14,MINT,30);
        devices=new Spinner(this,Spinner.MODE_DIALOG);
        devices.setPrompt("选择已配对的像素小店");
        devices.setBackgroundColor(0xff253051);
        add(devices,8);
        auto=new Switch(this);
        auto.setText("连接时自动校时");auto.setTextColor(INK);auto.setTextSize(17);
        auto.setChecked(prefs.getBoolean("auto",true));
        auto.setOnCheckedChangeListener((b,on)->prefs.edit().putBoolean("auto",on).apply());
        add(auto,26);
        text("自动校时只对上次点同步的音箱生效。如果系统限制后台运行，请允许本应用自启动，或手动同步。",14,MUTED,7);
        sync=new Button(this);sync.setTextColor(BG);sync.setTextSize(17);
        sync.setTypeface(Typeface.DEFAULT_BOLD);sync.setMinimumHeight(dp(54));
        GradientDrawable shape=new GradientDrawable();shape.setColor(MINT);shape.setCornerRadius(dp(14));
        sync.setBackground(shape);
        sync.setOnClickListener(v->action());
        add(sync,28);
        result=text(prefs.getString("result",""),15,INK,18);
        stamp=text("",14,MUTED,5);
        text("不需要网络或定位。只向所选音箱发送日期和北京时间。",13,MUTED,26);
        prefs.registerOnSharedPreferenceChangeListener(updates);
    }
    @Override public void onDestroy(){prefs.unregisterOnSharedPreferenceChangeListener(updates);super.onDestroy();}
    @Override public void onResume(){super.onResume();refresh();showStamp();}
    @Override public void onRequestPermissionsResult(int code,String[] permissions,int[] values){
        super.onRequestPermissionsResult(code,permissions,values);
        if(code==71){refresh();if(!LinkReceiver.allowed(this))result.setText("请在系统设置中允许附近设备权限。");}
    }
    private void refresh(){
        choices.clear();
        List<String> names=new ArrayList<>();
        int pos=0;
        boolean allowed=LinkReceiver.allowed(this);
        if(allowed){
            BluetoothAdapter adapter=getSystemService(BluetoothManager.class).getAdapter();
            if(adapter!=null && adapter.isEnabled()){
                String selected=prefs.getString("target","");
                for(BluetoothDevice d:adapter.getBondedDevices()){
                    if(!"Pixel Bakery".equals(d.getName())&&!selected.equals(d.getAddress()))continue;
                    String id=d.getAddress();
                    if(id.equals(selected))pos=choices.size();
                    names.add("Pixel Bakery   ·   "+id.substring(id.length()-5));
                    choices.add(d);
                }
            }
        }
        if(names.isEmpty())names.add(allowed?"请先开启蓝牙并配对音箱":"尚未允许附近设备权限");
        ArrayAdapter<String> list=new ArrayAdapter<String>(this,android.R.layout.simple_spinner_item,names){
            @Override public View getView(int i,View v,ViewGroup parent){
                TextView row=(TextView)super.getView(i,v,parent);
                row.setPadding(dp(14),dp(16),dp(14),dp(16));
                row.setTextColor(INK);row.setTextSize(16);return row;
            }
        };
        list.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        devices.setAdapter(list); devices.setSelection(pos);
        sync.setText(!allowed?"允许附近设备":choices.isEmpty()?"刷新已配对设备":"立即同步北京时间");
    }
    private void action(){
        if(sending)return;
        if(!LinkReceiver.allowed(this)){
            requestPermissions(new String[]{Manifest.permission.BLUETOOTH_CONNECT},71);
            return;
        }
        if(choices.isEmpty()){refresh();return;}
        BluetoothDevice d=choices.get(devices.getSelectedItemPosition());
        prefs.edit().putString("target",d.getAddress()).putBoolean("auto",auto.isChecked()).apply();
        sending=true;sync.setEnabled(false);result.setText("正在等待音箱确认…");
        new Thread(()->{
            String msg=LinkReceiver.send(getApplicationContext(),d,false);
            prefs.edit().putString("result",msg).apply();
            runOnUiThread(()->{sending=false;sync.setEnabled(true);result.setText(msg);showStamp();});
        },"clock-button").start();
    }
}
