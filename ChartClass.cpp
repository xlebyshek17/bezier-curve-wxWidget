#include <wx/dc.h>
#include <memory>

#include "ChartClass.h"
#include "vecmat.h"

// Funkcja pomocnicza do tworzenia macierzy obrotu
Matrix RotationMatrix(double alpha_deg) {
    Matrix m;
    double alpha_rad = alpha_deg * M_PI / 180.0;
    m.data[0][0] = cos(alpha_rad); m.data[0][1] = -sin(alpha_rad);
    m.data[1][0] = sin(alpha_rad); m.data[1][1] = cos(alpha_rad);
    return m;
}

// Funkcja pomocnicza do tworzenia macierzy translacji
Matrix TranslationMatrix(double dx, double dy) {
    Matrix m;
    m.data[0][2] = dx;
    m.data[1][2] = dy;
    return m;
}

// Funkcja pomocnicza do tworzenia macierzy skalowania
Matrix ScaleMatrix(double sx, double sy) {
    Matrix m;
    m.data[0][0] = sx;
    m.data[1][1] = sy;
    return m;
}

ChartClass::ChartClass(std::shared_ptr<ConfigClass> c)
{
    cfg= std::move(c);
    x_step=200;
}

void ChartClass::Set_Range()
{
 double xmin=9999.9,xmax=-9999.9,ymin=9999.9,ymax=-9999.9;
 double x,y,step;
 int i;

 xmin=cfg->Get_x_start();
 xmax=cfg->Get_x_stop();

 step=(cfg->Get_x_stop()-cfg->Get_x_start())/(double)x_step;
 x=cfg->Get_x_start();

 for (i=0;i<=x_step;i++)
  {
   y=GetFunctionValue(x);
   if (y>ymax) ymax=y;
   if (y<ymin) ymin=y;
   x=x+step;
  }

 y_min=ymin;
 y_max=ymax;
 x_min=xmin;
 x_max=xmax;
}


double ChartClass::GetFunctionValue(double x)
{
 if (cfg->Get_F_type()==1) return x*x;
 if (cfg->Get_F_type()==2) return 0.5*exp(4*x-3*x*x);
 return x+sin(x*4.0);
}

void ChartClass::Draw(wxDC *dc, int w, int h)
{
    std::cout << "Rysuję wykres: w= " <<  w << " h= " <<  h << std::endl;
    dc->SetBackground(wxBrush(wxColour(255, 255, 255)));
    dc->Clear();
    dc->SetPen(wxPen(wxColour(255, 0, 0)));
    //dc->DrawRectangle(10, 10, w - 20, h - 20);
    //dc->DrawText("Tu trzeba narysowac wykres", wxPoint(20, 20));

    dc->SetClippingRegion(wxRect(0, 0, w, h));

    Set_Range();

    double x0 = cfg->Get_x0();
    double x1 = cfg->Get_x1();
    double y0 = cfg->Get_y0();
    double y1 = cfg->Get_y1();

    // Parametry transformacji użytkownika
    double alpha = cfg->Get_Alpha();
    double dX = cfg->Get_dX();
    double dY = cfg->Get_dY();
    bool rotateCenter = cfg->RotateScreenCenter();

    // 4. Budowanie Macierzy Transformacji
    
    Matrix transformMatrix; // Startujemy z macierzy jednostkowej

    // A. Transformacja afiniczna (Obrót i Przesunięcie z suwaków)
    // Kolejność zależy od tego, czy obracamy wokół środka ekranu czy (0,0)
    
    Matrix R = RotationMatrix(alpha);
    Matrix T_user = TranslationMatrix(dX, dY);

    if (rotateCenter) 
    {
        // Obrót wokół środka "widoku" (zdefiniowanego przez x0, y0, x1, y1)
        double centerX = (x0 + x1) / 2.0;
        double centerY = (y0 + y1) / 2.0;

        transformMatrix = TranslationMatrix(centerX, centerY) * R * TranslationMatrix(-centerX, -centerY) * T_user;
    } 
    else 
    {
        // Obrót wokół (0,0) układu współrzędnych, potem przesunięcie
        transformMatrix = T_user * R;
    }

    // B. Skalowanie i Okienkowanie (World -> Screen)
    // Musimy mapować prostokąt świata [x0, x1] x [y0, y1] na ekran [0, w] x [h, 0]
    // Uwaga: Oś Y na ekranie rośnie w dół, w matematyce w górę.
    
    double sx = w / (x1 - x0);
    double sy = -h / (y1 - y0); // Minus bo odwracamy oś Y
    double tx = -x0 * sx;
    double ty = -y0 * sy + h;   // Przesunięcie, bo (0,0) ekranu jest w lewym górnym rogu

    Matrix M_screen_scale = ScaleMatrix(sx, sy);
    Matrix M_screen_trans = TranslationMatrix(tx, ty);
    
    // Macierz okienkowania: Najpierw skalujemy i odwracamy, potem przesuwamy do okna
    Matrix M_windowing = M_screen_trans * M_screen_scale;

    // C. Ostateczna macierz: Najpierw transformacje afiniczne (świat), potem rzut na ekran
    Matrix finalMatrix = M_windowing * transformMatrix;


    // 5. Rysowanie osi (opcjonalne, ale pomocne)
    dc->SetPen(wxPen(wxColour(0, 0, 255))); // Niebieskie osie
    double axisX1 = -100, axisY1 = 0, axisX2 = 100, axisY2 = 0;
    line2d(M_windowing, &axisX1, &axisY1, &axisX2, &axisY2); // Transformujemy tylko okienkowaniem, osie są stałe
    dc->DrawLine(axisX1, axisY1, axisX2, axisY2);
    
    axisX1 = 0; axisY1 = -100; axisX2 = 0; axisY2 = 100;
    line2d(M_windowing, &axisX1, &axisY1, &axisX2, &axisY2);
    dc->DrawLine(axisX1, axisY1, axisX2, axisY2);


    // 6. Rysowanie Wykresu
    dc->SetPen(wxPen(wxColour(255, 0, 0))); // Czerwony wykres
    
    double step = (cfg->Get_x_stop() - cfg->Get_x_start()) / (double)x_step;
    double x_curr = cfg->Get_x_start();
    
    for (int i = 0; i < x_step; i++)
    {
        // Pobieramy dwa kolejne punkty w "świecie"
        double x_next = x_curr + step;
        double y_curr = GetFunctionValue(x_curr);
        double y_next = GetFunctionValue(x_next);

        // Kopiujemy do zmiennych, które będą modyfikowane przez line2d
        double lx1 = x_curr;
        double ly1 = y_curr;
        double lx2 = x_next;
        double ly2 = y_next;

        // Transformacja punktów ze świata na ekran
        line2d(finalMatrix, &lx1, &ly1, &lx2, &ly2);

        // Rysowanie odcinka na ekranie
        // Sprawdzenie czy współrzędne mieszczą się w rozsądnych granicach (chociaż ClippingRegion to załatwia)
        dc->DrawLine((int)lx1, (int)ly1, (int)lx2, (int)ly2);

        x_curr = x_next;
    }
}

void ChartClass::line2d(Matrix t, double *x1, double *y1, double *x2, double *y2)
{
    Vector v1, v2;
    
    // Ustawiamy wektory współrzędnymi początkowymi (świat)
    v1.Set(*x1, *y1);
    v2.Set(*x2, *y2);

    // Mnożymy przez macierz transformacji
    // Uwaga: W vecmat.h operator to: Vector operator*(const Matrix, const Vector);
    // Więc kolejność: Macierz * Wektor
    v1 = t * v1;
    v2 = t * v2;

    // Zapisujemy wynik (współrzędne ekranowe) z powrotem do wskaźników
    *x1 = v1.GetX();
    *y1 = v1.GetY();
    *x2 = v2.GetX();
    *y2 = v2.GetY();
}

double ChartClass::Get_Y_min()
{
    Set_Range();
    return y_min;
}

double ChartClass::Get_Y_max()
{
    Set_Range();
    return y_max;
}