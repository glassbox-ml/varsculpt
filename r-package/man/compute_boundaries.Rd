\name{compute_boundaries}
\alias{compute_boundaries}
\title{Calcula boundaries MDLP}
\description{
Con \code{sorted=FALSE}, prepara y calcula los boundaries dentro de una única
llamada C++, sin devolver los vectores preparados a R. Con
\code{sorted=TRUE}, consume directamente una vista de los datos preparados.
}
\usage{
compute_boundaries(x, y, sorted = FALSE)
}
\arguments{
\item{x}{Vector numerico.}
\item{y}{Vector 0/1, misma longitud que \code{x}.}
\item{sorted}{Si \code{TRUE}, asume que \code{x}/\code{y} ya vienen limpiados,
binarizados y ordenados y utiliza la ruta C++ de bajo nivel sin copiar.}
}
\value{
Un data.frame con columnas \code{pto_corte}, \code{c1}, \code{c0}.
}
\examples{
compute_boundaries(c(5,1,3,2,4,6), c(1,0,0,0,1,1))
}
