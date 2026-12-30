package com.perpendox.phem;

// One entry of the file list: name, size or number of items, date, path and icon. Sorted by name.
// 檔案清單中的一個項目：名稱、大小或項目數、日期、路徑與圖示；依名稱排序。
public class FileChooserItem implements Comparable<FileChooserItem>{
    private String name;
    private String data;
    private String date;
    private String path;
    private String image;
    private int type;
    public static final int TYPE_PARENT = 101;
    public static final int TYPE_CURRENT = 102;
    public static final int TYPE_DIR = 103;
    public static final int TYPE_FILE = 104;
   
    public FileChooserItem(String n,String d, String dt, String p, String img, int t)
    {
            name = n;
            data = d;
            date = dt;
            path = p;
            image = img;
            type = t;
    }
    public String getName()
    {
            return name;
    }
    public String getData()
    {
            return data;
    }
    public String getDate()
    {
            return date;
    }
    public String getPath()
    {
            return path;
    }
    public String getImage() {
            return image;
    }
    public int getType() {
        return type;
    }
    public int compareTo(FileChooserItem o) {
            if(this.name != null)
                    return this.name.toLowerCase().compareTo(o.getName().toLowerCase());
            else
                    throw new IllegalArgumentException();
    }
}