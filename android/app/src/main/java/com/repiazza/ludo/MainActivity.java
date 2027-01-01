package com.repiazza.ludo;

import android.app.*;
import android.content.Intent;
import android.graphics.*;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.zip.*;

public final class MainActivity extends Activity {
    private String selected;
    private File reports;
    private static final int SAVE = 42;

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }

    private void button(LinearLayout panel, String title, View.OnClickListener action) {
        Button b = new Button(this);
        b.setText(title);
        b.setAllCaps(false);
        b.setTextSize(19);
        b.setTextColor(Color.WHITE);
        b.setBackgroundColor(title.equals("Jogar") ? 0xff136bc1 : 0xff243757);
        b.setOnClickListener(action);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(260),dp(56));
        lp.topMargin = dp(12);
        panel.addView(b, lp);
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        reports = new File(getFilesDir(), "reports");
        if (state != null) selected = state.getString("selected");
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setGravity(Gravity.CENTER);
        panel.setBackgroundColor(0xfff4f7fc);
        TextView logo = new TextView(this);
        logo.setText(android.text.Html.fromHtml("<font color='#136bc1'>L</font><font color='#08835b'>U</font><font color='#df9800'>D</font><font color='#dc394b'>O</font>"));
        logo.setTypeface(Typeface.DEFAULT_BOLD);
        logo.setTextSize(68);
        panel.addView(logo);
        button(panel,"Jogar", v -> startActivity(new Intent(this,GameActivity.class)));
        button(panel,"Relatórios", v -> listGames());
        scroll.addView(panel);
        setContentView(scroll);
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.putString("selected",selected);
    }

    private File file(String id, boolean ai) {
        return new File(reports,id + (ai ? ".ai.log" : ".log"));
    }

    private String description(String id) {
        String result = "Incompleta", winner = "";
        int totals = 0;
        try (BufferedReader lan = new BufferedReader(new FileReader(file(id,false)));
             BufferedReader ai = new BufferedReader(new FileReader(file(id,true)))) {
            String line;
            while ((line=lan.readLine()) != null) {
                if (line.startsWith("RESULT=")) result=line.substring(7);
                if (line.startsWith("WINNER=")) winner=line.substring(7);
                if (line.contains(" ROLLS=")) totals++;
            }
            while ((line=ai.readLine()) != null)
                if (totals==4 && line.equals("[Result \""+result+"\"]")) {
                    if (result.equals("ABORTED")) return "Interrompida";
                    if (result.equals("FINISHED") && winner.length()==1 && "BGYR".contains(winner))
                        return "Vitória • "+new String[]{"Azul","Verde","Amarelo","Vermelho"}["BGYR".indexOf(winner)];
                }
        } catch (IOException e) { return "Par indisponível"; }
        return "Incompleta";
    }

    private void listGames() {
        new Thread(() -> {
            String[] names = reports.list((dir,name) -> name.matches("LUDO_[0-9]{8}_[0-9]{6}_[0-9]{4}\\.log"));
            List<String> rows = new ArrayList<>(), ids = new ArrayList<>();
            if (names!=null) {
                Arrays.sort(names,Collections.reverseOrder());
                for (String name:names) {
                    String id=name.substring(0,name.length()-4);
                    ids.add(id);
                    rows.add(id.substring(11,13)+"/"+id.substring(9,11)+"/"+id.substring(5,9)+"  "+
                        id.substring(14,16)+":"+id.substring(16,18)+":"+id.substring(18,20)+"\n"+description(id));
                }
            }
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) return;
                new AlertDialog.Builder(this)
                    .setTitle(rows.isEmpty() ? "Nenhuma partida" : "Salvar ZIP • exporte antes de desinstalar")
                    .setItems(rows.toArray(new String[0]), (dialog,index) -> {
                        selected=ids.get(index);
                        if (!file(selected,true).isFile()) { notice("Falta o arquivo da IA"); return; }
                        Intent save=new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                            .setType("application/zip").putExtra(Intent.EXTRA_TITLE,selected+".zip");
                        try { startActivityForResult(save,SAVE); }
                        catch (android.content.ActivityNotFoundException e) { notice("Seletor de arquivos indisponível"); }
                    }).setNegativeButton("Voltar",null).show();
            });
        }).start();
    }

    private void notice(String text) {
        runOnUiThread(() -> Toast.makeText(this,text,Toast.LENGTH_LONG).show());
    }

    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if (request!=SAVE || result!=RESULT_OK || data==null || data.getData()==null || selected==null) return;
        String id=selected;
        new Thread(() -> {
            try {
                OutputStream out=getContentResolver().openOutputStream(data.getData());
                if (out==null) throw new IOException();
                try (ZipOutputStream zip=new ZipOutputStream(out)) {
                    byte[] buffer=new byte[8192];
                    for (File f:new File[]{file(id,false),file(id,true)}) {
                        zip.putNextEntry(new ZipEntry(f.getName()));
                        try (InputStream in=new FileInputStream(f)) {
                            int n;
                            while ((n=in.read(buffer))!=-1) zip.write(buffer,0,n);
                        }
                        zip.closeEntry();
                    }
                }
                notice("ZIP salvo com os dois relatórios");
            } catch (IOException | SecurityException e) { notice("Erro ao salvar o ZIP"); }
        }).start();
    }
}
